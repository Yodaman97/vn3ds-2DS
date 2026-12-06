#pragma once
#include "common.h"
#include <stdatomic.h>
bool update_https(const char *url, const char *file, char *body, size_t capacity,
                  u64 limit, atomic_bool *cancel, atomic_ullong *done, char *error, size_t error_len);
