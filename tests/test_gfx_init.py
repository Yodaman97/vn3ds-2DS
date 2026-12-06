"""Fault-inject every resource creation in the actual 3DS graphics startup.
Only the SDK boundary is replaced; compile the production init/exit bodies.
"""
import pathlib, subprocess, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
src = (root/'engine/source/3ds/gfx_3ds.c').read_text()
body = src[src.index('bool gfx_init(void)'):src.index('/* ---- textures')]
stub = r'''
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <assert.h>
typedef int C3D_RenderTarget;
typedef struct { bool allocated; } C3D_Tex;
typedef struct { float width,height,left,right,top,bottom; } Tex3DS_SubTexture;
typedef void *C2D_TextBuf;
#define C3D_DEFAULT_CMDBUF_SIZE 1
#define C2D_DEFAULT_MAX_OBJECTS 1
#define GFX_TOP 0
#define GFX_BOTTOM 1
#define GFX_LEFT 0
#define GFX_RIGHT 1
#define GPU_RGBA8 0
#define GPU_LINEAR 0
#define GPU_TEXFACE_2D 0
#define GPU_RB_DEPTH16 0
#define TOP_W 400
#define TOP_H 240
#define R_FAILED(x) ((x)<0)
static C3D_RenderTarget *top_t[2],*bottom_t,*cap_t[2],*snap_t;
static C3D_Tex cap_tex[2],snap_tex;
static Tex3DS_SubTexture cap_sub;
static C2D_TextBuf textbuf,measurebuf;
static bool snap_ok,cap_ok[2],c3d_ok,c2d_ok;
static int at,fail_at,live,screens; static bool initialized;
static bool alloc(void){return at++!=fail_at;}
static void gfxInitDefault(void){assert(!initialized);initialized=true;}
static void gfxSet3D(bool b){(void)b;}
static void gfxExit(void){assert(initialized);initialized=false;}
static bool C3D_Init(int n){(void)n;bool ok=alloc();live+=ok;return ok;}
static bool C2D_Init(int n){return C3D_Init(n);}
static void C2D_Prepare(void){}
static int fontEnsureMapped(void){return alloc()?0:-1;}
static C3D_RenderTarget *C2D_CreateScreenTarget(int a,int b){(void)a;(void)b;if(!alloc())return NULL;live++;screens++;return (void*)1;}
static bool C3D_TexInitVRAM(C3D_Tex *t,int w,int h,int f){(void)w;(void)h;(void)f;bool ok=alloc();t->allocated=ok;live+=ok;return ok;}
#define C3D_TexInit C3D_TexInitVRAM
static void C3D_TexSetFilter(C3D_Tex*t,int a,int b){(void)t;(void)a;(void)b;}
static C3D_RenderTarget *C3D_RenderTargetCreateFromTex(C3D_Tex*t,int a,int b,int c){(void)a;(void)b;(void)c;assert(t->allocated);if(!alloc())return NULL;live++;return (void*)1;}
static void C3D_TexDelete(C3D_Tex*t){assert(t->allocated);t->allocated=false;live--;}
static void C3D_RenderTargetDelete(C3D_RenderTarget*t){assert(t);live--;}
static C2D_TextBuf C2D_TextBufNew(int n){(void)n;if(!alloc())return NULL;live++;return (void*)1;}
static void C2D_TextBufDelete(C2D_TextBuf p){assert(p);live--;}
static void C2D_Fini(void){live--;}
static void C3D_Fini(void){live-=screens+1;screens=0;}
static void drain_pending(void){}
void gfx_exit(void);
'''
main = r'''
int main(int argc,char **argv){assert(argc==2);fail_at=atoi(argv[1]);bool ok=gfx_init();if(ok)gfx_exit();assert(!live&&!initialized);return 0;}
'''
with tempfile.TemporaryDirectory() as t:
    p=pathlib.Path(t);(p/'test.c').write_text(stub+body+main)
    subprocess.run(['cc','-std=c11','-Wall','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
    for fail in range(-1,15): subprocess.run([str(p/'test'),str(fail)],check=True)
print('PASS: graphics startup succeeds or cleans up at every injected SDK allocation failure')
