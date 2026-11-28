/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* ULIS-DMNA's effects.
 *   per module (ins_t)  the DRIVER (TUBE, CLIP, FUZZ: TONE, DRIVE, MIX), a lush stereo CHORUS (RATE, DEPTH, DELAY, MIX)
 *                       and a three-band EQ (a low shelf, a parametric mid with its width, a high shelf)
 *   shared (fx_t)       the DELAY (clock-synced, FEEDBACK, DAMPING, STEREO or PING-PONG) and the REVERB (SIZE,
 *                       DAMPING, LOW CUT, PRE-DELAY, WIDTH), fed by the modules' FX SENDs
 * All memory taken in fx_new / fx_set_rate (never while rendering). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fx fx_t;
typedef struct {
    /* the reverb (the names of KONSEQUENT 37's) */
    int rv_on, rv_type, rv_pitch;
    float rv_decay, rv_pre, rv_size, rv_mod, rv_rate, rv_locut, rv_hicut, rv_pmix, rv_swell, rv_mix;
    float rv_width, rv_level;
    /* the delay */
    float dl_seconds, dl_fb, dl_tone, dl_level, dl_to_rv;      /* (dl_tone: 1 bright .. 0 damped) */
    int dl_ping;
} fx_params_t;

fx_t *fx_new(float sample_rate);
void fx_free(fx_t *f);
void fx_set_rate(fx_t *f, float sample_rate);   /* (clears) */
void fx_clear(fx_t *f);
/* one sample: the delay's and the reverb's sends in, their returns out */
void fx_tick(fx_t *f, const fx_params_t *p, float dl_l, float dl_r, float rv_l, float rv_r, float *l, float *r);

/* a part's insert chain */
#define INS_CHMAX 16384
typedef struct { float b0, b1, b2, a1, a2, z1[2], z2[2]; } biquad_t;
typedef struct {
    float sr;
    float dlp[2];
    float chbuf[INS_CHMAX], chlp[2], chph, chph2;
    int chw, chlen;
    biquad_t eq[3];
    float last_low, last_mid, last_midf, last_high, last_high2;
} ins_t;
typedef struct {
    int drive_on, drive_mode;      /* TUBE, CLIP, FUZZ */
    float drive, drive_tone, drive_mix;
    int chorus_on;
    float chorus_rate, chorus_depth, chorus_delay, chorus_mix;
    float low, mid, midf, midq, high;    /* dB, dB, Hz, Q, dB */
} ins_params_t;
void ins_reset(ins_t *s, float sample_rate);
void ins_tick(ins_t *s, const ins_params_t *p, float *l, float *r);

#ifdef __cplusplus
}
#endif
