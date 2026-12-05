#pragma once
#include "common.h"

/* Self-updates are disabled in this fork for v0.3.2, for every version.
 * Existing update.cfg files cannot enable them. Install builds manually.
 * Keep the version and API for existing UI and host callers. */
#ifndef VN3DS_VERSION
#define VN3DS_VERSION "dev"
#endif

typedef enum { UPD_IDLE, UPD_CHECKING, UPD_DOWNLOADING, UPD_INSTALLING, UPD_DONE, UPD_FAILED } UpdateState;

typedef struct {
    volatile UpdateState state;
    char latest[24];        /* the newest release's tag, once known */
    volatile u64 done, total;
    char error[96];
} UpdateStatus;

extern UpdateStatus UPDATE;
extern const char *update_version_override;   /* the desktop build's --version (tests) */

/* No-op in v0.3.2: no network, filesystem or thread side effects. */
void update_poll(void);
void update_stop(void);
/* 1 when version a is newer than b ("v1.2.3" against "v1.2"), 0 when not,
 * -1 when either isn't a version. */
int update_compare(const char *a, const char *b);
