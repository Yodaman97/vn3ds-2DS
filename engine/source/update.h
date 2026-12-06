#pragma once
#include "common.h"
#include "platform.h"
#include <stdatomic.h>
#ifndef VN3DS_VERSION
#define VN3DS_VERSION "dev"
#endif
typedef enum { UPD_IDLE, UPD_CHECKING, UPD_AVAILABLE, UPD_DOWNLOADING, UPD_INSTALLING, UPD_DONE, UPD_FAILED } UpdateState;
typedef struct {
    atomic_int state;
    char latest[24], error[128], notes[2048];
    atomic_ullong done, total;
    bool auto_check, development;
} UpdateStatus;
extern UpdateStatus UPDATE;
extern const char *update_version_override;
const char *update_current(void);
void update_poll(void);
void update_stop(void);
void update_check(void);
void update_install(void);
void update_recover(void);
void update_configure(bool auto_check, bool development);
int update_compare(const char *a, const char *b);

bool update_busy(void);
void update_screen_open(void);
void update_screen_input(const Input *in);
void update_screen_draw(int eye);
