/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
#pragma once
#include "um.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int p; float v; } um_set_t;            /* a parameter and its value; p -1 ends a list */
typedef struct { const char *name, *category; const um_set_t *set; } um_preset_t;
extern const um_preset_t UM_PRESETS[];
extern const int UM_NPRESETS;                 /* INIT PATCH + three SIGNATURE sounds */
extern const um_preset_t UM_LEGACY[];                /* the old bank (Legacy folder, MPC, tests) */
extern const int UM_NLEGACY;
void um_legacy_values(int i, float *out);
void um_preset_values(int i, float *out);               /* every parameter's value in factory sound i (UM_NPARAM) */

#ifdef __cplusplus
}
#endif
