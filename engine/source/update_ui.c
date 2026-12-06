#include "update.h"
#include "app.h"
static int selected, notes_page;
static bool confirm_install, confirm_recover;
void update_screen_open(void)
{
    E.screen = SCR_UPDATE; E.overlay = OV_NONE; selected = notes_page = 0;
    confirm_install = confirm_recover = false;
}
void update_screen_input(const Input *in)
{
    /* Keep installation in the unloaded library context until disk writes finish. */
    int state = atomic_load(&UPDATE.state);
    bool installing = state == UPD_DOWNLOADING || state == UPD_INSTALLING;
    if (in->down & KEY_B_) { if (!installing) E.screen = SCR_GAMELIST; return; }
    if (in->down & KEY_UP_) selected = (selected + 5) % 6;
    if (in->down & KEY_DOWN_) selected = (selected + 1) % 6;
    if (in->down & KEY_L_) { if (notes_page) notes_page--; }
    if (in->down & KEY_R_) notes_page++;
    bool activate = in->down & KEY_A_;
    if ((in->down & KEY_TOUCH_) && in->tx >= 8 && in->tx < 312 && in->ty >= 42 && in->ty < 222) {
        selected = (in->ty - 42) / 30; activate = true;
    }
    if (!activate) return;
    if (selected == 5) { if (!installing) E.screen = SCR_GAMELIST; return; }
    if (update_busy()) return;
    if (selected == 0) { notes_page = 0; update_check(); }
    if (selected == 1) {
        if (confirm_install) { update_install(); confirm_install = false; }
        else if (atomic_load(&UPDATE.state) == UPD_AVAILABLE) confirm_install = true;
    } else confirm_install = false;
    if (selected == 2) update_configure(!UPDATE.auto_check, UPDATE.development);
    if (selected == 3) update_configure(UPDATE.auto_check, !UPDATE.development);
    if (selected == 4) {
        if (confirm_recover) { update_recover(); confirm_recover = false; }
        else confirm_recover = true;
    } else confirm_recover = false;
}
void update_screen_draw(int eye)
{
    gfx_rect(0, 0, eye < 0 ? 320 : 400, 240, RGBA(16,16,20,255));
    if (eye < 0) {
        gfx_text("VN3DS-2DS Updates", 12, 10, .65f, 0xffffffff);
        const char *labels[] = {"Check for Updates", confirm_install ? "Confirm installation" : "Install available update",
            UPDATE.auto_check ? "Automatic checks: On" : "Automatic checks: Off",
            UPDATE.development ? "Channel: Development (untested)" : "Channel: Stable",
            confirm_recover ? "Confirm previous-version recovery" : "Restore previous version", "Back to library"};
        for (int i = 0; i < 6; i++) {
            ui_rrect(8, 42 + i * 30, 304, 27, 7, i == selected ? RGBA(65,65,80,255) : RGBA(30,30,38,255));
            gfx_text(labels[i], 15, 48 + i * 30, .45f, 0xffffffff);
        }
        return;
    }
    int state = atomic_load(&UPDATE.state);
    char line[180]; snprintf(line, sizeof(line), "Installed: %s", update_current());
    gfx_text(line, 12, 10, .55f, 0xffffffff);
    const char *status = state == UPD_CHECKING ? "Checking fork releases..." : state == UPD_AVAILABLE ? "Update available. Review notes before installing."
        : state == UPD_DOWNLOADING ? "Downloading verified update..." : state == UPD_INSTALLING ? "Preserving backup and installing..."
        : state == UPD_DONE ? "Restart from Homebrew Launcher to use the restored/new player."
        : state == UPD_FAILED ? UPDATE.error : "Offline play is always available.";
    char wrapped[4096]; ui_wrap(status, 375, .43f, wrapped, sizeof(wrapped));
    gfx_text(wrapped, 12, 32, .43f, 0xffffffff);
    if (!update_busy()) {
        snprintf(line, sizeof(line), "Available: %s", UPDATE.latest[0] ? UPDATE.latest : "not checked / none published");
        gfx_text(line, 12, 70, .48f, 0xffffffff);
        ui_wrap(UPDATE.notes, 375, .43f, wrapped, sizeof(wrapped));
        int lines = ui_count_lines(wrapped), maxpage = lines > 0 ? (lines - 1) / 7 : 0;
        if (notes_page > maxpage) notes_page = maxpage;
        char *p = wrapped;
        for (int i = 0; i < notes_page * 7 && *p; i++) { char *e = strchr(p, '\n'); p = e ? e + 1 : p + strlen(p); }
        char *e = p;
        for (int i = 0; i < 7 && *e; i++) { char *next = strchr(e, '\n'); if (!next) break; if (i == 6) { *next = 0; break; } e = next + 1; }
        gfx_text(p, 12, 95, .43f, 0xccccccff);
        snprintf(line, sizeof(line), "L/R: release notes %d/%d", notes_page + 1, maxpage + 1);
        gfx_text(line, 12, 220, .4f, 0xaaaaaaff);
    } else {
        u64 done = atomic_load(&UPDATE.done), total = atomic_load(&UPDATE.total);
        snprintf(line, sizeof(line), "%llu / %llu bytes", (unsigned long long)done, (unsigned long long)total);
        gfx_text(line, 12, 100, .5f, 0xffffffff);
        ui_progress_bar(12, 130, 376, 12, total ? (float)done / total : 0, 0x333333ff, 0x99ccffff);
    }
}
