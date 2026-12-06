#pragma once
#include "common.h"
#define UPDATE_REPO "Yodaman97/vn3ds-2DS"
#define UPDATE_MARKER "VN3DS-2DS:fork-executable:1"
#define UPDATE_MAX_SIZE (16u * 1024 * 1024)
typedef struct {
    char version[24], channel[16], sha[65], notes[2048];
    u64 size;
    bool hardware_verified;
} UpdateManifest;
int update_compare(const char *a, const char *b);
bool update_manifest(const char *text, const char *channel, UpdateManifest *out);
bool update_hash_file(const char *path, char hex[65], u64 *size);
bool update_valid_executable(const char *path, const char *sha, u64 size, bool require_fork);
bool update_install_file(const char *self, const char *stage, const UpdateManifest *m,
                         u64 free_bytes, char *error, size_t error_len);
bool update_recover_file(const char *self, bool requested, char *error, size_t error_len);
