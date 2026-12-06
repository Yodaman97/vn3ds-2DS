/* Fork-only updater. Automatic checks notify; installation is always manual.
 * Thread lifecycle and socket ownership follow the inherited updater. */
#include "update.h"
#include "update_core.h"
#include "update_http.h"
#include "app.h"
#include "fetch.h"
#include "net.h"
#include <sys/statvfs.h>
#ifdef __3DS__
#include <3ds.h>
static Thread worker;
#else
#include <pthread.h>
static pthread_t worker;
#endif
UpdateStatus UPDATE;
const char *update_version_override;
static bool started, running, checked, soc_held;
static atomic_bool cancel, finished;
static int action;
static u64 start_time;
static UpdateManifest manifest;
static char self[480], channel[16];
const char *update_current(void) { return update_version_override ? update_version_override : VN3DS_VERSION; }
static void fail(const char *msg) { snprintf(UPDATE.error, sizeof(UPDATE.error), "%s", msg); atomic_store(&UPDATE.state, UPD_FAILED); }
static u64 available(void)
{
    struct statvfs st;
    if (statvfs(platform_sdmc(), &st)) return 0;
    return (u64)st.f_bavail * st.f_frsize;
}
static void run(void *unused)
{
    (void)unused;
    char url[512], error[128] = "Update failed";
    if (action == 1) {
        char body[4096];
        snprintf(url, sizeof(url), "https://github.com/" UPDATE_REPO "/releases/download/updates-%s/update.txt", channel);
#ifdef VN_UPDATE_TEST
        if (getenv("VN_UPDATE_TEST_BASE")) snprintf(url, sizeof(url), "%s/manifest", getenv("VN_UPDATE_TEST_BASE"));
#endif
        if (!update_https(url, NULL, body, sizeof(body), sizeof(body)-1, &cancel, &UPDATE.done, error, sizeof(error))) goto bad;
        if (!update_manifest(body, channel, &manifest)) { snprintf(error, sizeof(error), "Invalid or unapproved fork update manifest"); goto bad; }
        snprintf(UPDATE.latest, sizeof(UPDATE.latest), "%s", manifest.version);
        snprintf(UPDATE.notes, sizeof(UPDATE.notes), "%s", manifest.notes);
        atomic_store(&UPDATE.total, manifest.size);
        atomic_store(&UPDATE.state, update_compare(manifest.version, update_current()) == 1 ? UPD_AVAILABLE : UPD_IDLE);
    } else if (action == 2) {
        char stage[512]; snprintf(stage, sizeof(stage), "%s.download", self);
        if (available() < manifest.size + 131072) { snprintf(error, sizeof(error), "Not enough free SD space"); goto bad; }
        snprintf(url, sizeof(url), "https://github.com/" UPDATE_REPO "/releases/download/%s/vn3ds-2DS-%s.3dsx", manifest.version, manifest.version);
#ifdef VN_UPDATE_TEST
        if (getenv("VN_UPDATE_TEST_BASE")) snprintf(url, sizeof(url), "%s/player", getenv("VN_UPDATE_TEST_BASE"));
#endif
        if (!update_https(url, stage, NULL, 0, manifest.size, &cancel, &UPDATE.done, error, sizeof(error))) goto bad;
        if (atomic_load(&cancel)) { remove(stage); goto end; }
        atomic_store(&UPDATE.state, UPD_INSTALLING);
        if (!update_install_file(self, stage, &manifest, available(), error, sizeof(error))) goto bad;
        atomic_store(&UPDATE.state, UPD_DONE);
    } else {
        if (!update_recover_file(self, true, error, sizeof(error))) goto bad;
        atomic_store(&UPDATE.state, UPD_DONE);
    }
    goto end;
bad:
    fail(error);
end:
    atomic_store(&finished, true);
}
#ifndef __3DS__
static void *host_run(void *p) { run(p); return NULL; }
#endif
static void join_worker(void)
{
    if (!running) return;
#ifdef __3DS__
    threadJoin(worker, U64_MAX); threadFree(worker);
#else
    pthread_join(worker, NULL);
#endif
    running = false;
    if (soc_held) net_soc_release();
    soc_held = false;
}
bool update_busy(void)
{
    int s = atomic_load(&UPDATE.state);
    return s == UPD_CHECKING || s == UPD_DOWNLOADING || s == UPD_INSTALLING;
}
static void begin(int task)
{
    if (task != 3 && atomic_load(&UPDATE.state) == UPD_DONE) { app_toast("Restart the player before checking again"); return; }
    if (running || app_single_game || FETCH.busy || net_rx_busy()) { app_toast("Updates unavailable during a transfer or standalone game"); return; }
    if (task != 1 && (E.screen != SCR_UPDATE || E.loaded)) { fail("Return to the library before installing updates"); return; }
    if (task != 1 && (!self[0] || strncmp(self, platform_sdmc(), strlen(platform_sdmc())))) { fail("Launch the player from SD to install or recover"); return; }
    if (task == 2 && atomic_load(&UPDATE.state) != UPD_AVAILABLE) return;
    if (task != 3 && !net_soc_acquire()) { fail("Wi-Fi unavailable; offline play is unaffected"); return; }
    soc_held = task != 3; action = task;
    snprintf(channel, sizeof(channel), "%s", UPDATE.development ? "development" : "stable");
    UPDATE.error[0] = 0; atomic_store(&cancel, false); atomic_store(&finished, false);
    atomic_store(&UPDATE.done, 0);
    atomic_store(&UPDATE.state, task == 1 ? UPD_CHECKING : task == 2 ? UPD_DOWNLOADING : UPD_INSTALLING);
#ifdef __3DS__
    worker = threadCreate(run, NULL, 64 * 1024, 0x31, -2, false);
    running = worker != NULL;
#else
    running = pthread_create(&worker, NULL, host_run, NULL) == 0;
#endif
    if (!running) { if (soc_held) net_soc_release(); soc_held = false; fail("Insufficient memory for update worker"); }
}
void update_check(void) { begin(1); }
void update_install(void) { begin(2); }
void update_recover(void) { begin(3); }
void update_configure(bool automatic, bool development)
{
    if (running) return;
    UPDATE.auto_check = automatic; UPDATE.development = development;
    memset(&manifest, 0, sizeof(manifest)); UPDATE.latest[0] = UPDATE.notes[0] = 0;
    if (atomic_load(&UPDATE.state) != UPD_DONE) atomic_store(&UPDATE.state, UPD_IDLE);
    char path[400]; snprintf(path, sizeof(path), "%s/fork-update.cfg", E.root);
    FILE *f = fopen(path, "wb");
    if (f) { fprintf(f, "auto=%d\ndevelopment=%d\n", automatic, development); fclose(f); }
    else app_toast("Could not save update preferences");
}
void update_poll(void)
{
    if (!started) {
        started = true; start_time = platform_ms();
        snprintf(self, sizeof(self), "%s", platform_self_path() ? platform_self_path() : "");
        char path[400], line[80]; snprintf(path, sizeof(path), "%s/fork-update.cfg", E.root);
        FILE *f = fopen(path, "rb");
        while (f && fgets(line, sizeof(line), f)) {
            if (!strcmp(line, "auto=1\n")) UPDATE.auto_check = true;
            if (!strcmp(line, "development=1\n")) UPDATE.development = true;
        }
        if (f) fclose(f);
        /* Old update.cfg URLs and flags are intentionally ignored. */
        char error[128]; size_t n = strlen(self); const char *suffix = ".previous.3dsx";
        bool backup = n > strlen(suffix) && !strcmp(self + n - strlen(suffix), suffix);
        if (backup) self[n - strlen(suffix)] = 0;
        if (self[0] && !app_single_game && !strncmp(self, platform_sdmc(), strlen(platform_sdmc()))) {
            if (!update_recover_file(self, backup, error, sizeof(error))) fail(error);
            else if (backup) { atomic_store(&UPDATE.state, UPD_DONE); app_toast("Previous player restored. Restart from Homebrew Launcher."); }
        }
    }
    if (running) {
        if (!atomic_load(&finished)) return;
        join_worker();
        if (atomic_load(&UPDATE.state) == UPD_DONE) { app_toast("Player replaced. Restart from Homebrew Launcher."); E.toast_t = 10; }
        return;
    }
    if (!checked && atomic_load(&UPDATE.state) != UPD_DONE && E.screen == SCR_GAMELIST && UPDATE.auto_check && platform_ms() - start_time > 8000) { checked = true; begin(1); }
}
void update_stop(void) { atomic_store(&cancel, true); join_worker(); }
