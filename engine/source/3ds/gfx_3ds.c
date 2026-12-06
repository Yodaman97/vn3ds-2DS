/* citro2d implementation of gfx.h.
 *
 * Stereo: the top screen runs in 3D mode with separate left/right render
 * targets; the portable renderer draws the scene once per eye with per-layer
 * horizontal offsets. When the slider is at 0 only the left eye is drawn,
 * as in the libctru stereoscopic example. */

#include <3ds.h>
#include "../vfs.h"
#include <citro2d.h>
#include <citro3d.h>
#include <zlib.h>

#include "../gfx.h"
#include "../jpeg.h"

#define DRAW_DEPTH 0.5f

struct GfxTex {
    struct GfxTex *pending_next;
    C3D_Tex tex;
    Tex3DS_SubTexture sub;
    u16 iw, ih;   /* the image's size (sub is the gfx_tex_window part) */
};

static C3D_RenderTarget *top_t[2], *bottom_t, *cap_t[2], *snap_t;
static C3D_Tex snap_tex;   /* in linear memory, so the CPU can read it back */
static bool snap_ok, c3d_ok, c2d_ok;
static C3D_Tex cap_tex[2];
static bool cap_ok[2];
static Tex3DS_SubTexture cap_sub;
static C2D_TextBuf textbuf, measurebuf;
static GfxTex *pending;

static void drain_pending(void)
{
    while (pending) {
        GfxTex *t = pending;
        pending = t->pending_next;
        C3D_TexDelete(&t->tex);
        free(t);
    }
}

static inline u32 col(u32 rgba)
{
    return C2D_Color32((u8)(rgba >> 24), (u8)(rgba >> 16), (u8)(rgba >> 8), (u8)rgba);
}

bool gfx_init(void)
{
    gfxInitDefault();
    gfxSet3D(true);
    c3d_ok = C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    if (!c3d_ok) goto fail;
    c2d_ok = C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2);
    if (!c2d_ok) goto fail;
    C2D_Prepare();
    if (R_FAILED(fontEnsureMapped())) goto fail;
    top_t[0] = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    top_t[1] = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    bottom_t = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    if (!top_t[0] || !top_t[1] || !bottom_t) goto fail;
    for (int i = 0; i < 2; i++) {
        cap_ok[i] = C3D_TexInitVRAM(&cap_tex[i], 512, 256, GPU_RGBA8);
        if (cap_ok[i]) {
            C3D_TexSetFilter(&cap_tex[i], GPU_LINEAR, GPU_LINEAR);
            cap_t[i] = C3D_RenderTargetCreateFromTex(&cap_tex[i], GPU_TEXFACE_2D, 0, GPU_RB_DEPTH16);
            cap_ok[i] = cap_t[i] != NULL;
            if (!cap_ok[i]) C3D_TexDelete(&cap_tex[i]);
        }
    }
    snap_ok = C3D_TexInit(&snap_tex, 512, 256, GPU_RGBA8);
    if (snap_ok) {
        snap_t = C3D_RenderTargetCreateFromTex(&snap_tex, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH16);
        snap_ok = snap_t != NULL;
        if (!snap_ok) C3D_TexDelete(&snap_tex);
    }
    cap_sub.width = TOP_W;
    cap_sub.height = TOP_H;
    cap_sub.left = 0.0f;
    cap_sub.right = TOP_W / 512.0f;
    /* A texture target uses Mtx_Ortho with scene y = 0 at the first memory
     * row, which is v = 1.0: the capture reads back upright. (top < bottom
     * would mean "rotated" to citro2d, so never swap them.) */
    cap_sub.top = 1.0f;
    cap_sub.bottom = 1.0f - TOP_H / 256.0f;
    textbuf = C2D_TextBufNew(8192);
    measurebuf = C2D_TextBufNew(1024);
    if (!textbuf || !measurebuf) goto fail;
    return true;
fail:
    gfx_exit();
    return false;
}

void gfx_exit(void)
{
    drain_pending();
    if (textbuf) C2D_TextBufDelete(textbuf);
    if (measurebuf) C2D_TextBufDelete(measurebuf);
    textbuf = measurebuf = NULL;
    if (snap_t)
        C3D_RenderTargetDelete(snap_t);
    if (snap_ok)
        C3D_TexDelete(&snap_tex);
    for (int i = 0; i < 2; i++) {
        if (cap_t[i])
            C3D_RenderTargetDelete(cap_t[i]);
        if (cap_ok[i])
            C3D_TexDelete(&cap_tex[i]);
    }
    if (c2d_ok) C2D_Fini();
    if (c3d_ok) C3D_Fini();
    c2d_ok = c3d_ok = false;
    gfxExit();
}

/* ---- textures ---------------------------------------------------------- */

GfxTex *gfx_tex_load(const char *path, u32 *bytes)
{
    VFile *f = vf_open(path);
    if (!f)
        return NULL;
    u8 hdr[36];
    if (vf_read(f, hdr, 36) != 36 || memcmp(hdr, "CTEX", 4) != 0) {
        vf_close(f);
        return NULL;
    }
    int fmt = rd_u16(hdr + 6), tw = rd_u16(hdr + 8), th = rd_u16(hdr + 10);
    int iw = rd_u16(hdr + 12), ih = rd_u16(hdr + 14);
    u32 flags = rd_u32(hdr + 24), raw = rd_u32(hdr + 28), stored = rd_u32(hdr + 32);
    if (fmt > 2 || tw < 8 || th < 8 || tw > 1024 || th > 1024 ||
        (tw & (tw - 1)) || (th & (th - 1)) || iw < 1 || ih < 1 || iw > tw || ih > th ||
        stored > 8u * 1024 * 1024) { vf_close(f); return NULL; }
    GPU_TEXCOLOR gfmt = fmt == 0 ? GPU_RGBA8 : fmt == 1 ? GPU_RGB8 : GPU_RGB565;

    GfxTex *t = calloc(1, sizeof(GfxTex));
    if (!t || !C3D_TexInit(&t->tex, (u16)tw, (u16)th, gfmt)) {
        free(t);
        vf_close(f);
        return NULL;
    }
    bool ok = t->tex.size == raw;
    if (ok && (flags & 2)) {
        /* baseline JPEG, decoded straight into the tiled RGB565 texture */
        u8 *jpg = fmt == 2 || fmt == 1 ? malloc(stored) : NULL;
        ok = jpg && vf_read(f, jpg, stored) == stored;
        int w = 0, h = 0;
        ok = ok && (fmt == 1 ? jpeg_decode_tiled888(jpg, stored, t->tex.data, tw, th, &w, &h)
                             : jpeg_decode_tiled565(jpg, stored, t->tex.data, tw, th, &w, &h)) == JPEG_OK &&
             w == iw && h == ih;
        free(jpg);
    } else if (ok && (flags & 1)) {
        u8 *packed = malloc(stored);
        ok = packed && vf_read(f, packed, stored) == stored;
        if (ok) {
            uLongf n = raw;
            ok = uncompress(t->tex.data, &n, packed, stored) == Z_OK && n == raw;
        }
        free(packed);
    } else if (ok) {
        ok = vf_read(f, t->tex.data, raw) == raw;
    }
    vf_close(f);
    if (!ok) {
        C3D_TexDelete(&t->tex);
        free(t);
        return NULL;
    }
    C3D_TexFlush(&t->tex);
    C3D_TexSetFilter(&t->tex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&t->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    t->sub.width = t->iw = (u16)iw;
    t->sub.height = t->ih = (u16)ih;
    t->sub.left = 0.0f;
    t->sub.top = 1.0f;
    t->sub.right = (float)iw / (float)tw;
    t->sub.bottom = 1.0f - (float)ih / (float)th;
    *bytes = raw;
    return t;
}

void gfx_tex_window(GfxTex *t, int x, int y, int w, int h)
{
    if (!t)
        return;
    float tw = (float)t->tex.width, th = (float)t->tex.height;
    t->sub.width = (u16)w;
    t->sub.height = (u16)h;
    t->sub.left = (float)x / tw;
    t->sub.right = (float)(x + w) / tw;
    t->sub.top = 1.0f - (float)y / th;
    t->sub.bottom = 1.0f - (float)(y + h) / th;
}

void gfx_tex_size(GfxTex *t, int *w, int *h)
{
    *w = t ? t->iw : 0;
    *h = t ? t->ih : 0;
}

GfxTex *gfx_tex_alloc(int tw, int th, int fmt, int iw, int ih)
{
    GPU_TEXCOLOR gfmt = fmt == 0 ? GPU_RGBA8 : fmt == 1 ? GPU_RGB8 : GPU_RGB565;
    GfxTex *t = calloc(1, sizeof(GfxTex));
    if (!t || !C3D_TexInit(&t->tex, (u16)tw, (u16)th, gfmt)) {
        free(t);
        return NULL;
    }
    C3D_TexSetFilter(&t->tex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&t->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    t->sub.width = t->iw = (u16)iw;
    t->sub.height = t->ih = (u16)ih;
    t->sub.left = 0.0f;
    t->sub.top = 1.0f;
    t->sub.right = (float)iw / (float)tw;
    t->sub.bottom = 1.0f - (float)ih / (float)th;
    return t;
}

GfxTex *gfx_tex_create(int tw, int th, int fmt, int iw, int ih)
{
    GfxTex *t = gfx_tex_alloc(tw, th, fmt, iw, ih);
    if (t)
        memset(t->tex.data, 0, t->tex.size);
    return t;
}

void *gfx_tex_data(GfxTex *t) { return t->tex.data; }

void gfx_tex_commit(GfxTex *t) { C3D_TexFlush(&t->tex); }

void gfx_tex_free(GfxTex *t)
{
    if (!t)
        return;
    /* The GPU may still be reading it; free after the next frame sync. */
    t->pending_next = pending;
    pending = t;
}

/* ---- frame / targets --------------------------------------------------- */

void gfx_frame_begin(void)
{
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    drain_pending();
    C2D_TextBufClear(textbuf);
}

void gfx_frame_end(void)
{
    C3D_FrameEnd(0);
}

void gfx_target_top(int eye, u32 clear)
{
    C2D_TargetClear(top_t[eye], col(clear));
    C2D_SceneBegin(top_t[eye]);
}

void gfx_target_bottom(u32 clear)
{
    C2D_TargetClear(bottom_t, col(clear));
    C2D_SceneBegin(bottom_t);
}

void gfx_target_capture(int eye, u32 clear)
{
    if (!cap_ok[eye])
        return;
    C2D_TargetClear(cap_t[eye], col(clear));
    C2D_SceneBegin(cap_t[eye]);
}

void gfx_target_snapshot(u32 clear)
{
    if (!snap_ok)
        return;
    C2D_TargetClear(snap_t, col(clear));
    C2D_SceneBegin(snap_t);
}

static int morton8(int x, int y)
{
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
}

bool gfx_snapshot_read(u16 *out, int w, int h)
{
    if (!snap_ok)
        return false;
    GSPGPU_InvalidateDataCache(snap_tex.data, snap_tex.size);
    const u8 *px = snap_tex.data;
    for (int y = 0; y < h; y++) {
        int sy = y * TOP_H / h;
        for (int x = 0; x < w; x++) {
            int sx = x * TOP_W / w;
            /* tiled RGBA8, bytes A,B,G,R; scene row 0 is the first tile row */
            const u8 *p = px + (((sy / 8) * (512 / 8) + sx / 8) * 64 + morton8(sx & 7, sy & 7)) * 4;
            out[y * w + x] = (u16)(((p[3] >> 3) << 11) | ((p[2] >> 2) << 5) | (p[1] >> 3));
        }
    }
    return true;
}

GfxTex *gfx_tex_from_rgb565(const u16 *px, int w, int h)
{
    int tw = 8, th = 8;
    while (tw < w)
        tw *= 2;
    while (th < h)
        th *= 2;
    GfxTex *t = gfx_tex_create(tw, th, 2, w, h);
    if (!t)
        return NULL;
    u16 *d = t->tex.data;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            d[((y / 8) * (tw / 8) + x / 8) * 64 + morton8(x & 7, y & 7)] = px[y * w + x];
    C3D_TexFlush(&t->tex);
    return t;
}

void gfx_draw_capture(int eye, float alpha)
{
    if (!cap_ok[eye] || alpha <= 0)
        return;
    C2D_Image img = {&cap_tex[eye], &cap_sub};
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, C2D_Color32f(1, 1, 1, alpha), 0.0f);
    C2D_DrawImageAt(img, 0, 0, DRAW_DEPTH, &tint, 1.0f, 1.0f);
}

/* ---- primitives -------------------------------------------------------- */

void gfx_image(GfxTex *t, float x, float y, float w, float h, float angle, float alpha)
{
    if (!t || alpha <= 0)
        return;
    /* Negative sizes mirror: C2D_DrawImage swaps the UVs and C2Di_CalcQuad
     * uses fabs() for the extent, so the pivot stays at the box centre.
     * (Swapping sub.top/bottom instead would mean "rotated" to citro2d.) */
    float aw = fabsf(w), ah = fabsf(h);
    C2D_Image img = {&t->tex, &t->sub};
    C2D_DrawParams p;
    p.pos.x = x + aw / 2;
    p.pos.y = y + ah / 2;
    p.pos.w = w;
    p.pos.h = h;
    p.center.x = aw / 2;
    p.center.y = ah / 2;
    p.depth = DRAW_DEPTH;
    p.angle = angle;
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, C2D_Color32f(1, 1, 1, alpha), 0.0f);
    C2D_DrawImage(img, &p, alpha < 1.0f ? &tint : NULL);
}

void gfx_rect(float x, float y, float w, float h, u32 rgba)
{
    if ((rgba & 0xFF) == 0)
        return;
    C2D_DrawRectSolid(x, y, DRAW_DEPTH, w, h, col(rgba));
}

void gfx_gradient(float x, float y, float w, float h, u32 top, u32 bottom)
{
    C2D_DrawRectangle(x, y, DRAW_DEPTH, w, h, col(top), col(top), col(bottom), col(bottom));
}

void gfx_triangle(float x0, float y0, float x1, float y1, float x2, float y2, u32 rgba)
{
    if ((rgba & 0xFF) == 0)
        return;
    u32 c = col(rgba);
    C2D_DrawTriangle(x0, y0, c, x1, y1, c, x2, y2, c, DRAW_DEPTH);
}

void gfx_circle(float x, float y, float r, u32 rgba)
{
    if ((rgba & 0xFF) == 0 || r <= 0)
        return;
    C2D_DrawCircleSolid(x, y, DRAW_DEPTH, r, col(rgba));
}

void gfx_line(float x0, float y0, float x1, float y1, float thick, u32 rgba)
{
    if ((rgba & 0xFF) == 0)
        return;
    u32 c = col(rgba);
    C2D_DrawLine(x0, y0, c, x1, y1, c, thick, DRAW_DEPTH);
}

void gfx_draw_capture_part(int eye, float sx, float sy, float sw, float sh,
                           float dx, float dy, float dw, float dh, float alpha)
{
    if (!cap_ok[eye] || alpha <= 0 || sw <= 0 || sh <= 0)
        return;
    Tex3DS_SubTexture sub;
    sub.width = (u16)sw;
    sub.height = (u16)sh;
    sub.left = sx / 512.0f;
    sub.right = (sx + sw) / 512.0f;
    sub.top = 1.0f - sy / 256.0f;
    sub.bottom = 1.0f - (sy + sh) / 256.0f;
    C2D_Image img = {&cap_tex[eye], &sub};
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, C2D_Color32f(1, 1, 1, alpha), 0.0f);
    C2D_DrawImageAt(img, dx, dy, DRAW_DEPTH, alpha < 1.0f ? &tint : NULL, dw / sw, dh / sh);
}

/* ---- text (system font) ------------------------------------------------ */

void gfx_text(const char *s, float x, float y, float scale, u32 rgba)
{
    if (!s || !*s || (rgba & 0xFF) == 0)
        return;
    C2D_Text text;
    C2D_TextParse(&text, textbuf, s);
    C2D_TextOptimize(&text);
    C2D_DrawText(&text, C2D_WithColor, x, y, DRAW_DEPTH, scale, scale, col(rgba));
}

float gfx_text_width(const char *s, float scale)
{
    if (!s || !*s)
        return 0;
    C2D_TextBufClear(measurebuf);
    C2D_Text text;
    C2D_TextParse(&text, measurebuf, s);
    float w = 0, h = 0;
    C2D_TextGetDimensions(&text, scale, scale, &w, &h);
    return w;
}

/* citro2d draws the system font at 30 / cellHeight of its native size and
 * spaces lines by ceil(scale * that * lineFeed); match it so wrapping agrees
 * with what C2D_DrawText produces. */
static float font_scale(void)
{
    return 30.0f / (float)fontGetGlyphInfo(fontGetSystemFont())->cellHeight;
}

float gfx_glyph_advance(u32 cp, float scale)
{
    CFNT_s *font = fontGetSystemFont();
    int idx = fontGlyphIndexFromCodePoint(font, cp);
    charWidthInfo_s *cw = fontGetCharWidthInfo(font, idx);
    return cw ? cw->charWidth * scale * font_scale() : 0;
}

float gfx_line_height(float scale)
{
    return ceilf(scale * font_scale() * fontGetInfo(fontGetSystemFont())->lineFeed);
}

float gfx_slider(void)
{
    return osGet3DSliderState();
}
