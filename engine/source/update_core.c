/* Bounded manifest validation and journaled 3DSX replacement. No network or UI.
 * File names are derived from the actual launched executable, never manifests. */
#include "update_core.h"
#include "sha256.h"
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

static bool version(const char *s, unsigned v[3], bool *test)
{
    if (!s || *s++ != 'v') return false;
    for (int i = 0; i < 3; i++) {
        if (!isdigit((unsigned char)*s)) return false;
        unsigned n = 0, digits = 0;
        while (isdigit((unsigned char)*s)) {
            if (++digits > 3) return false;
            n = n * 10 + (unsigned)(*s++ - '0');
        }
        v[i] = n;
        if (i < 2 && *s++ != '.') return false;
    }
    *test = !strcmp(s, "-test");
    return !*s || *test;
}
int update_compare(const char *a, const char *b)
{
    unsigned va[3], vb[3]; bool ta, tb;
    if (!version(a, va, &ta) || !version(b, vb, &tb)) return -1;
    for (int i = 0; i < 3; i++) if (va[i] != vb[i]) return va[i] > vb[i];
    return !ta && tb;
}
bool update_manifest(const char *text, const char *channel, UpdateManifest *m)
{
    memset(m, 0, sizeof(*m));
    if (!text || strlen(text) > 4095 || (strcmp(channel, "stable") && strcmp(channel, "development"))) return false;
    char magic[32], repo[64]; unsigned verified; unsigned long long size;
    int used = 0;
    /* Deliberately fixed, small format: no URLs or filesystem paths accepted. */
    if (sscanf(text, "%31s %63s %15s %23s %llu %64s %u%n", magic, repo, m->channel,
               m->version, &size, m->sha, &verified, &used) != 7 ||
        strcmp(magic, "vn3ds-2ds-update-1") || strcmp(repo, UPDATE_REPO) ||
        strcmp(channel, m->channel) || size < 64 || size > UPDATE_MAX_SIZE || verified > 1 ||
        strlen(m->sha) != 64 || text[used] != '\n') return false;
    for (int i = 0; i < 64; i++) if (!isxdigit((unsigned char)m->sha[i]) || isupper((unsigned char)m->sha[i])) return false;
    unsigned v[3]; bool test;
    if (!version(m->version, v, &test) || v[0] != 0 || !((v[1] == 3 && v[2] >= 3 && v[2] <= 9) || (v[1] == 4 && v[2] == 0))) return false;
    /* A later development pass must explicitly extend this version ceiling. */
    if (!strcmp(channel, "stable") && (test || !verified)) return false;
    if (!strcmp(channel, "development") && !test) return false;
    const char *notes = text + used + 1;
    if (strlen(notes) >= sizeof(m->notes)) return false;
    for (const char *p = notes; *p; p++) if ((unsigned char)*p < 32 && *p != '\n' && *p != '\t') return false;
    strcpy(m->notes, notes); m->size = size; m->hardware_verified = verified;
    return true;
}
bool update_hash_file(const char *path, char hex[65], u64 *size)
{
    FILE *f = fopen(path, "rb"); if (!f) return false;
    Sha256 s; sha256_init(&s); u8 buf[8192], digest[32]; size_t n; u64 total = 0;
    while ((n = fread(buf, 1, sizeof(buf), f))) { sha256_update(&s, buf, n); total += n; }
    bool ok = !ferror(f); fclose(f);
    if (!ok) return false;
    sha256_final(&s, digest);
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    if (size) *size = total;
    return true;
}
bool update_valid_executable(const char *path, const char *sha, u64 size, bool require_fork)
{
    char actual[65]; u64 bytes;
    if (!update_hash_file(path, actual, &bytes) || (sha && strcmp(sha, actual)) ||
        (size && size != bytes) || bytes < 32 || bytes > UPDATE_MAX_SIZE) return false;
    FILE *f = fopen(path, "rb"); if (!f) return false;
    u8 h[32]; bool ok = fread(h, 1, 32, f) == 32 && !memcmp(h, "3DSX", 4);
    if (ok) {
        u32 data = rd_u32(h + 24), bss = rd_u32(h + 28);
        u16 hdr = rd_u16(h + 4), rh = rd_u16(h + 6);
        u64 sections = (u64)rd_u32(h + 16) + rd_u32(h + 20) + data;
        ok = hdr >= 32 && hdr <= bytes && rh >= 8 && rh <= 64 && !(rh % 4) &&
             bss <= data && rd_u32(h + 16) > 0 && sections <= 64u * 1024 * 1024 &&
             (u64)hdr + 3u * rh + sections - bss <= bytes;
    }
    /* A stock upstream executable cannot satisfy the fork manifest plus marker. */
    bool found = !require_fork; size_t matched = 0; int c;
    rewind(f);
    while (ok && !found && (c = fgetc(f)) != EOF) {
        if (c == UPDATE_MARKER[matched]) matched++;
        else matched = c == UPDATE_MARKER[0] ? 1 : 0;
        if (matched == strlen(UPDATE_MARKER)) found = true;
    }
    fclose(f); return ok && found;
}
static bool names(const char *self, char old[512], char journal[512])
{
    size_t n = self ? strlen(self) : 0;
    if (n < 6 || n > 460 || strcmp(self + n - 5, ".3dsx")) return false;
    snprintf(old, 512, "%s.previous.3dsx", self);
    snprintf(journal, 512, "%s.update-journal", self);
    return true;
}
static bool error(char *out, size_t n, const char *s) { snprintf(out, n, "%s", s); return false; }
static bool sync_close(FILE *f)
{
    bool ok = fflush(f) == 0;
    if (ok && fsync(fileno(f)) && errno != ENOSYS && errno != EINVAL) ok = false;
    if (fclose(f)) ok = false;
    return ok;
}
static bool journal_read(const char *path, char old[65], char next[65])
{
    FILE *f = fopen(path, "rb"); if (!f) return false;
    bool ok = fscanf(f, "vn3ds-2ds-journal-1 %64s %64s", old, next) == 2 && strlen(old) == 64 && strlen(next) == 64;
    fclose(f); return ok;
}
bool update_recover_file(const char *self, bool requested, char *out, size_t len)
{
    char old[512], journal[512], oldsha[65], nextsha[65];
    if (!names(self, old, journal)) return error(out, len, "No SD 3DSX launch path");
    struct stat st;
    if (stat(journal, &st)) return !requested || error(out, len, "No recovery backup recorded");
    if (!journal_read(journal, oldsha, nextsha)) return error(out, len, "Recovery journal is damaged; restore backup manually");
    if (!requested && update_valid_executable(self, nextsha, 0, true)) return true;
    if (!requested && update_valid_executable(self, oldsha, 0, false)) return true;
    if (!update_valid_executable(old, oldsha, 0, true)) return error(out, len, "Recovery backup failed verification");
    char displaced[512]; snprintf(displaced, sizeof(displaced), "%s.displaced", self);
    if (!stat(displaced, &st)) return error(out, len, "Previous recovery interrupted; inspect .displaced file");
    bool exists = !stat(self, &st);
    if (exists && rename(self, displaced)) return error(out, len, "Cannot stage recovery");
    if (rename(old, self)) {
        if (exists) rename(displaced, self);
        return error(out, len, "Cannot restore backup; keep recovery files");
    }
    remove(journal);
    if (exists) remove(displaced);
    return true;
}
bool update_install_file(const char *self, const char *stage, const UpdateManifest *m,
                         u64 free_bytes, char *out, size_t len)
{
    char old[512], journal[512], oldsha[65]; u64 oldsize;
    if (!names(self, old, journal) || !strcmp(self, stage)) return error(out, len, "Unsupported executable path");
    if (free_bytes < 65536) return error(out, len, "Insufficient SD space for installation");
    if (!update_valid_executable(stage, m->sha, m->size, true)) return error(out, len, "Downloaded executable failed validation");
    if (!update_hash_file(self, oldsha, &oldsize) || !update_valid_executable(self, oldsha, oldsize, true))
        return error(out, len, "Current executable cannot be backed up safely");
    /* All three paths are beside the launch file, on the same filesystem. */
    if (strncmp(stage, self, strlen(self)) || strcmp(stage + strlen(self), ".download"))
        return error(out, len, "Staging path is not beside executable");
    FILE *f = fopen(journal, "wb");
    if (!f) return error(out, len, "Cannot write recovery journal");
    bool wrote = fprintf(f, "vn3ds-2ds-journal-1 %s %s\n", oldsha, m->sha) > 0;
    if (!sync_close(f) || !wrote) return error(out, len, "Cannot flush recovery journal");
    if (remove(old) && errno != ENOENT) return error(out, len, "Cannot replace previous backup");
    if (rename(self, old)) return error(out, len, "Cannot preserve current executable");
    if (rename(stage, self)) {
        rename(old, self);
        return error(out, len, "Install interrupted; backup retained");
    }
    return true;
}
