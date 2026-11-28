/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The knobs' curves: from a knob's 0..1 to its unit. Shared by the engine and the display's texts. */
#pragma once
#include <math.h>

static inline float uc_cutoff(float v) { return 20.0f * powf(1000.0f, v); }                 /* 20 Hz .. 20 kHz */
static inline float uc_time(float v) { return 0.001f * powf(15000.0f, v); }                 /* 1 ms .. 15 s */
static inline float uc_hold(float v) { return v < 0.002f ? 0.0f : 0.001f * powf(5000.0f, v); }   /* 0 .. 5 s */
static inline float uc_porta(float v) { return v < 0.002f ? 0.0f : 0.002f * powf(5000.0f, v); }  /* an octave: 0 .. 10 s */
static inline float uc_lfo1(float v, int wave)          /* Hz (TRK: a ratio to the note) */
{
    return wave == 10 ? 20.0f * powf(1000.0f, v) : wave == 11 ? 0.25f * powf(32.0f, v) : 0.05f * powf(600.0f, v);
}
static inline float uc_lfo2(float v) { return 0.05f * powf(500.0f, v); }                      /* 0.05 .. 25 Hz */
static inline float uc_tune(float v) { return (float)lroundf((v - 0.5f) * 14.0f); }          /* -7 .. +7 semitones */
static inline float uc_fine(float v) { return (v - 0.5f) * 100.0f; }                         /* cents */
static inline float uc_tempo(float v) { return 40.0f + 200.0f * v; }
static inline int uc_split(float v) { return 24 + (int)lroundf(72.0f * v); }                  /* C1 .. C7 */
static inline float uc_eqf(float v) { return 200.0f * powf(40.0f, v); }                      /* 200 Hz .. 8 kHz */
static inline float uc_db15(float v) { return (v - 0.5f) * 30.0f; }                          /* -15 .. +15 dB */
static inline float uc_bip(float v) { return (v - 0.5f) * 2.0f; }                            /* -1 .. 1 */
static inline float uc_bip2(float v) { float e = uc_bip(v); return e * fabsf(e); }           /* fine near the middle */
static inline float uc_delta(float v) { return uc_bip(v) * 3.0f; }                           /* +-3 octaves apart */
static inline float uc_transpose(float v) { return (float)lroundf((v - 0.5f) * 24.0f); }     /* -12 .. +12 */
