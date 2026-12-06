/* Authenticated HTTPS only; the manifest never supplies a network address. */
#include "update_http.h"
#include <curl/curl.h>
#include <unistd.h>
#include <errno.h>
#ifdef __3DS__
#include "../third_party/update_ca.h"
#endif

typedef struct { FILE *file; char *body; size_t used, capacity; u64 limit; atomic_bool *cancel; atomic_ullong *done; } Sink;
static size_t write_body(char *data, size_t size, size_t count, void *arg)
{
    Sink *s = arg;
    if (size && count > SIZE_MAX / size) return 0;
    size_t n = size * count;
    if (atomic_load(s->cancel) || n > s->limit - s->used) return 0;
    if (s->file) { if (fwrite(data, 1, n, s->file) != n) return 0; }
    else {
        if (n >= s->capacity - s->used) return 0;
        memcpy(s->body + s->used, data, n); s->body[s->used + n] = 0;
    }
    s->used += n; atomic_store(s->done, s->used); return n;
}
static int progress(void *arg, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d)
{ (void)a; (void)b; (void)c; (void)d; return atomic_load((atomic_bool *)arg); }
static bool allowed(const char *url)
{
    CURLU *u = curl_url(); if (!u) return false;
    char *scheme = NULL, *host = NULL, *port = NULL, *user = NULL;
    bool ok = curl_url_set(u, CURLUPART_URL, url, 0) == CURLUE_OK &&
        curl_url_get(u, CURLUPART_SCHEME, &scheme, 0) == CURLUE_OK && !strcmp(scheme, "https") &&
        curl_url_get(u, CURLUPART_HOST, &host, 0) == CURLUE_OK &&
        (
#ifdef VN_UPDATE_TEST
         !strcmp(host, "127.0.0.1") ||
#endif
         !strcmp(host, "github.com") || !strcmp(host, "release-assets.githubusercontent.com") ||
         !strcmp(host, "objects.githubusercontent.com"));
#ifndef VN_UPDATE_TEST
    if (curl_url_get(u, CURLUPART_PORT, &port, 0) == CURLUE_OK && strcmp(port, "443")) ok = false;
#endif
    if (curl_url_get(u, CURLUPART_USER, &user, 0) == CURLUE_OK) ok = false;
    curl_free(scheme); curl_free(host); curl_free(port); curl_free(user); curl_url_cleanup(u); return ok;
}
bool update_https(const char *url, const char *file, char *body, size_t capacity,
                  u64 limit, atomic_bool *cancel, atomic_ullong *done, char *error, size_t error_len)
{
    /* No process-global cleanup: other libraries may also use curl. */
    if (curl_global_init(CURL_GLOBAL_DEFAULT)) return false;
    CURL *c = curl_easy_init(); if (!c) return false;
    Sink sink = {.body=body, .capacity=capacity, .limit=limit, .cancel=cancel, .done=done};
    char next[4096]; snprintf(next, sizeof(next), "%s", url); bool ok = false;
    for (int redirect = 0; redirect < 6 && !atomic_load(cancel); redirect++) {
        if (!allowed(next)) { snprintf(error, error_len, "Untrusted update redirect"); break; }
        sink.used = 0; atomic_store(done, 0);
        if (body && capacity) body[0] = 0;
        sink.file = file ? fopen(file, "wb") : NULL;
        if (file && !sink.file) { snprintf(error, error_len, "Cannot write staged download"); break; }
        curl_easy_setopt(c, CURLOPT_URL, next);
        curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 0L);
        if (curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https") != CURLE_OK ||
            curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L) != CURLE_OK ||
            curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L) != CURLE_OK ||
            curl_easy_setopt(c, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2) != CURLE_OK) {
            snprintf(error, error_len, "Required TLS verification unavailable");
            if (sink.file) fclose(sink.file);
            break;
        }
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, 300L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 64L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 20L);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(c, CURLOPT_USERAGENT, "VN3DS-2DS updater/1");
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_body);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &sink);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, cancel);
#ifdef VN_UPDATE_TEST
        if (getenv("VN_UPDATE_TEST_CA")) curl_easy_setopt(c, CURLOPT_CAINFO, getenv("VN_UPDATE_TEST_CA"));
#endif
#ifdef __3DS__
        struct curl_blob ca = {(void *)update_ca, sizeof(update_ca)-1, CURL_BLOB_NOCOPY};
        if (curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca) != CURLE_OK) {
            snprintf(error, error_len, "Certificate trust store unavailable");
            if (sink.file) fclose(sink.file);
            break;
        }
#endif
        CURLcode result = curl_easy_perform(c); long status = 0;
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
        bool flushed = true;
        if (sink.file) {
            flushed = fflush(sink.file) == 0;
            if (flushed && fsync(fileno(sink.file)) && errno != ENOSYS && errno != EINVAL) flushed = false;
            if (fclose(sink.file)) flushed = false;
            sink.file = NULL;
        }
        if (result != CURLE_OK || !flushed) {
            snprintf(error, error_len, "Download failed: %.60s", curl_easy_strerror(result)); break;
        }
        if (status == 200) { ok = true; break; }
        char *location = NULL;
        curl_easy_getinfo(c, CURLINFO_REDIRECT_URL, &location);
        if (status < 300 || status >= 400 || !location || strlen(location) >= sizeof(next)) {
            snprintf(error, error_len, "No published update (HTTP %ld)", status); break;
        }
        snprintf(next, sizeof(next), "%s", location);
    }
    curl_easy_cleanup(c);
    if (!ok && file) remove(file);
    return ok;
}
