#pragma once
#include "common.h"
/* Charged allocations include 32 bytes each for allocator metadata/alignment.
 * No image, texture, decoded audio or Python object is copied. */
#define ROLLBACK_BUDGET (256u * 1024)
#define ROLLBACK_HISTORY_BUDGET (ROLLBACK_BUDGET - 2048u)
#define ROLLBACK_STEP_MAX (64u * 1024)
#define ROLLBACK_STEPS 32
void rollback_clear(void);
void rollback_reset(void);
void rollback_capture(void);
bool rollback_restore(void);
const char *rollback_reason(void);
size_t rollback_bytes(void);
int rollback_count(void);
void rollback_audio(u8 channel, s32 res, bool loop, bool queued);
void rollback_control(int mode, bool value);
