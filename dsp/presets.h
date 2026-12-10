/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
#pragma once
#include "ulis.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int p; float v; } ud_set_t;            /* a parameter and its value; p -1 ends a list */
typedef struct { const char *name, *category; const ud_set_t *set; } ud_preset_t;
extern const ud_preset_t UD_PRESETS[];
extern const int UD_NPRESETS;                 /* INIT PATCH + three SIGNATURE sounds */
extern const ud_preset_t UD_LEGACY[];                /* the old bank (Legacy folder, MPC, tests) */
extern const int UD_NLEGACY;
void ud_legacy_values(int i, float *out);
void ud_preset_values(int i, float *out);               /* every parameter's value in factory sound i (UD_NPARAM) */

#ifdef __cplusplus
}
#endif
