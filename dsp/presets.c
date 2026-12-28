/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The factory performances: each INIT with a few parameters changed. The knobs in their own 0..1 (CUTOFF 0.5 is
 * 630 Hz, 0.6 1.26 kHz, 0.7 2.5 kHz; the envelope times 0.3 about 20 ms, 0.5 120 ms, 0.6 320 ms, 0.7 0.8 s, 0.8 2 s;
 * a mixer level of 0.5 is unity, past it O.DRIVE). */
#include "presets.h"
#include "EnvReach.h"

#define E { -1, 0 }
#define A(p, v) { P1(p), v }
#define B(p, v) { P2(p), v }
#define G(p, v) { p, v }
#define E1A(a, d, s, r) A(MP_E1_A, a), A(MP_E1_D, d), A(MP_E1_S, s), A(MP_E1_R, r)
#define E2A(a, d, s, r) A(MP_E2_A, a), A(MP_E2_D, d), A(MP_E2_S, s), A(MP_E2_R, r)
#define E1B(a, d, s, r) B(MP_E1_A, a), B(MP_E1_D, d), B(MP_E1_S, s), B(MP_E1_R, r)
#define E2B(a, d, s, r) B(MP_E2_A, a), B(MP_E2_D, d), B(MP_E2_S, s), B(MP_E2_R, r)
#define DUAL G(P_PLAYMODE, PLM_DUAL)

static const ud_set_t S_INIT[] = { E };

/* ---------------------------------------------------------------------- PADS --- */
static const ud_set_t S_VELVET[] = {         /* the signature: two wide super-saw layers, ULIS 1 binaural, slow and lush */
    DUAL, A(MP_DETUNE, 0.55f), A(MP_MX_O2, 0.42f), A(MP_O2_WAVE, W_SQUARE), A(MP_O2_FINE, 0.56f), A(MP_V_BIN, 1),
    A(MP_CUTOFF, 0.55f), A(MP_RES, 0.18f), A(MP_F_ENV, 0.7f), A(MP_DELTA, 0.62f), E1A(0.72f, 0.75f, 0.45f, 0.8f), E2A(0.62f, 0.7f, 0.9f, 0.8f),
    A(MP_CH_ON, 1), A(MP_FXSEND, 0.55f), A(MP_PAN, 0.4f),
    B(MP_O1_WAVE, W_SAW), B(MP_DETUNE, 0.35f), B(MP_O1_TUNE, 0.5f), B(MP_MX_O1, 0.48f), B(MP_CUTOFF, 0.48f), B(MP_F_ENV, 0.66f),
    E1B(0.75f, 0.8f, 0.5f, 0.82f), E2B(0.66f, 0.7f, 0.85f, 0.82f), B(MP_FXSEND, 0.6f), B(MP_PAN, 0.6f), B(MP_LEVEL, 0.7f),
    G(P_FX_BAL, 0.7f), G(P_RV_SIZE, 0.72f), E };
static const ud_set_t S_HAZE[] = {           /* binaural, the two filter peaks apart, LFO 1 sweeping the ears in opposite phase */
    A(MP_V_BIN, 1), A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_TRI), A(MP_MX_O2, 0.45f), A(MP_O2_TUNE, 0.5f), A(MP_O2_FINE, 0.58f),
    A(MP_DETUNE, 0.3f), A(MP_CUTOFF, 0.5f), A(MP_RES, 0.42f), A(MP_DELTA, 0.68f), A(MP_F_SRC, FS_LFO1), A(MP_F_LFO, 0.78f),
    A(MP_L1_WAVE, L1_SINE), A(MP_L1_RATE, 0.28f), A(MP_L1_PHASE, 0.5f), E2A(0.7f, 0.7f, 0.85f, 0.82f),
    A(MP_FXSEND, 0.55f), G(P_FX_BAL, 0.75f), G(P_RV_SIZE, 0.75f), E };
static const ud_set_t S_CATHEDRAL[] = {      /* GLASS against a sine a fifth up, a long bloom */
    A(MP_O1_WAVE, W_ALT4), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 1.0f), A(MP_MX_O2, 0.3f), A(MP_DETUNE, 0.25f), A(MP_OSC_TGT, TG_1),
    A(MP_CUTOFF, 0.68f), A(MP_KTRK, KT_FULL), E2A(0.55f, 0.85f, 0.55f, 0.88f), A(MP_V_PAN, 0.7f),
    A(MP_CH_ON, 1), A(MP_FXSEND, 0.7f), G(P_FX_BAL, 0.85f), G(P_RV_SIZE, 0.9f), G(P_RV_DAMP, 0.35f), E };
static const ud_set_t S_BLOOM[] = {          /* the filter opening slowly as the PWM swirls */
    A(MP_O1_WAVE, W_SQUARE), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.35f), A(MP_O2_FINE, 0.45f),
    A(MP_WM_SRC, WM_LFO1), A(MP_WAVEPWM, 0.75f), A(MP_L1_RATE, 0.33f), A(MP_OSC_TGT, TG_1),
    A(MP_CUTOFF, 0.36f), A(MP_RES, 0.3f), A(MP_F_ENV, 0.83f), E1A(0.8f, 0.82f, 0.6f, 0.82f), E2A(0.6f, 0.7f, 0.9f, 0.82f),
    A(MP_CH_ON, 1), A(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.7f), E };
static const ud_set_t S_CHOIR[] = {          /* VOX through two band-passes side by side: vowels */
    A(MP_O1_WAVE, W_ALT1), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.2f), A(MP_DETUNE, 0.45f),
    A(MP_ROUTE, RT_PARALLEL), A(MP_FT_PAR, FPA_2BP), A(MP_CUTOFF, 0.62f), A(MP_RES, 0.5f), A(MP_DELTA, 0.82f),
    A(MP_F_SRC, FS_LFO1), A(MP_F_LFO, 0.6f), A(MP_L1_RATE, 0.25f), E2A(0.62f, 0.7f, 0.9f, 0.8f),
    A(MP_CH_ON, 1), A(MP_CH_DEPTH, 0.7f), A(MP_FXSEND, 0.6f), G(P_FX_BAL, 0.8f), E };
static const ud_set_t S_STRINGS[] = {
    DUAL, A(MP_DETUNE, 0.42f), A(MP_CUTOFF, 0.6f), A(MP_FT_ST, FST_2PLP), A(MP_KTRK, KT_FULL), E2A(0.58f, 0.7f, 0.9f, 0.76f),
    A(MP_CH_ON, 1), A(MP_CH_RATE, 0.45f), A(MP_CH_DEPTH, 0.65f), A(MP_L2_TRIG, L2T_ON), A(MP_L2_PITCH, 0.2f), A(MP_L2_RATE, 0.62f),
    A(MP_FXSEND, 0.45f), A(MP_PAN, 0.35f),
    B(MP_O1_WAVE, W_SAW), B(MP_O1_TUNE, 0.5f), B(MP_O1_FINE, 0.55f), B(MP_DETUNE, 0.3f), B(MP_CUTOFF, 0.66f), B(MP_FT_ST, FST_1PLP),
    E2B(0.6f, 0.7f, 0.9f, 0.78f), B(MP_CH_ON, 1), B(MP_FXSEND, 0.45f), B(MP_PAN, 0.65f), B(MP_LEVEL, 0.72f),
    G(P_FX_BAL, 0.8f), E };
static const ud_set_t S_WARPED[] = {         /* a pad that won't sit still: smooth random pitch, a slow sweep */
    A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_ALT5), A(MP_MX_O2, 0.4f), A(MP_DETUNE, 0.38f), A(MP_V_BIN, 1),
    A(MP_PM_SRC, PM_LFO1), A(MP_PITCHMOD, 0.56f), A(MP_L1_WAVE, L1_NOISE), A(MP_L1_RATE, 0.3f),
    A(MP_CUTOFF, 0.52f), A(MP_RES, 0.25f), A(MP_V_VAR, 0.7f), E2A(0.66f, 0.7f, 0.9f, 0.85f),
    A(MX_SRC(0), SRC_LFO2), A(MX_DST(0), DST_CUTOFF), A(MX_AMT(0), 0.62f), A(MP_L2_TRIG, L2T_ON), A(MP_L2_RATE, 0.15f), A(MP_L2_PITCH, 0),
    A(MP_FXSEND, 0.6f), G(P_FX_BAL, 0.75f), G(P_RV_SIZE, 0.8f), E };

/* ---------------------------------------------------------------------- KEYS --- */
static const ud_set_t S_DOMKEYS[] = {
    A(MP_O1_WAVE, W_SQUARE), A(MP_WAVEPWM, 0.25f), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.3f), A(MP_O2_FINE, 0.54f),
    A(MP_CUTOFF, 0.45f), A(MP_RES, 0.12f), A(MP_F_ENV, 0.8f), A(MP_KTRK, KT_FULL), E1A(0.0f, 0.68f, 0.25f, 0.62f), E2A(0.0f, 0.78f, 0.3f, 0.62f),
    A(MP_VEL_FENV, 0.6f), A(MP_CH_ON, 1), A(MP_FXSEND, 0.3f), A(MP_V_PAN, 0.5f), E };
static const ud_set_t S_OBSIDIAN[] = {       /* an electric piano: a sine and a cross-modulated sine, tremolo */
    A(MP_O1_WAVE, W_SINE), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.5f), A(MP_MX_O2, 0.25f),
    A(MP_PM_SRC, PM_CROSS), A(MP_PITCHMOD, 0.74f), A(MP_OSC_TGT, TG_1),
    A(MX_SRC(0), SRC_ENV1), A(MX_DST(0), DST_XMOD), A(MX_AMT(0), 0.75f), E1A(0.0f, 0.62f, 0.0f, 0.55f),
    A(MP_CUTOFF, 0.8f), E2A(0.0f, 0.82f, 0.2f, 0.62f), A(MP_VEL_VCA, 0.6f),
    A(MP_L2_TRIG, L2T_ON), A(MP_L2_RATE, 0.5f), A(MP_L2_VCA, 0.35f), A(MP_L2_PITCH, 0), A(MP_CH_ON, 1), A(MP_FXSEND, 0.3f), E };
static const ud_set_t S_CLAV[] = {
    A(MP_O1_WAVE, W_PULSE), A(MP_WAVEPWM, 0.4f), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.3f),
    A(MP_FT_ST, FST_2PBP), A(MP_CUTOFF, 0.62f), A(MP_RES, 0.35f), A(MP_F_ENV, 0.78f), A(MP_KTRK, KT_FULL),
    E1A(0.0f, 0.45f, 0.0f, 0.4f), E2A(0.0f, 0.6f, 0.0f, 0.38f), A(MP_VEL_FENV, 0.7f),
    A(MP_DRV_ON, 1), A(MP_DRV_DRIVE, 0.35f), A(MP_FXSEND, 0.15f), E };
static const ud_set_t S_DRAWBAR[] = {
    A(MP_O1_WAVE, W_ALT2), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.5f), A(MP_MX_O2, 0.22f), A(MP_CUTOFF, 0.85f),
    E2A(0.05f, 0.5f, 1.0f, 0.3f), A(MP_VEL_VCA, 0), A(MP_DRV_ON, 1), A(MP_DRV_DRIVE, 0.25f), A(MP_DRV_TONE, 0.6f),
    A(MP_CH_ON, 1), A(MP_CH_RATE, 0.62f), A(MP_CH_DEPTH, 0.4f), A(MP_FXSEND, 0.25f), G(P_FX_BAL, 0.85f), E };
static const ud_set_t S_TOYBOX[] = {
    A(MP_O1_WAVE, W_ALT3), A(MP_O2_WAVE, W_SQUARE), A(MP_O2_TUNE, 1.0f), A(MP_MX_O2, 0.2f), A(MP_CUTOFF, 0.7f), A(MP_KTRK, KT_FULL),
    E2A(0.0f, 0.62f, 0.0f, 0.55f), A(MP_FXSEND, 0.4f), G(P_FX_BAL, 0.3f), G(P_DL_DIV, DV_8T), A(MP_MX_O1, 0.62f), E };

/* ---------------------------------------------------------------------- BASS --- */
static const ud_set_t S_SUBDOM[] = {         /* a round, heavy solo bass: vintage resonance, a quick filter snap */
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_SQUARE), A(MP_MX_O1, 0.6f), A(MP_MX_O2, 0.55f), A(MP_O2_FINE, 0.47f),
    A(MP_CUTOFF, 0.34f), A(MP_RES, 0.3f), A(MP_RESTYPE, RES_1), A(MP_F_ENV, 0.8f), A(MP_KTRK, KT_HALF),
    E1A(0.0f, 0.55f, 0.2f, 0.4f), E2A(0.0f, 0.6f, 0.85f, 0.38f), A(MP_FXSEND, 0), E };
static const ud_set_t S_STRAP[] = {          /* four detuned voices on one note, the O.DRIVE pushed */
    A(MP_V_MODE, VM_UNISON), A(MP_V_UNI, UN_LEVEL2), A(MP_O1_WAVE, W_SAW), A(MP_MX_O1, 0.72f), A(MP_MX_O2, 0.0f),
    A(MP_CUTOFF, 0.4f), A(MP_RES, 0.22f), A(MP_F_ENV, 0.78f), E1A(0.0f, 0.58f, 0.3f, 0.45f), E2A(0.0f, 0.6f, 0.9f, 0.4f),
    A(MP_DRV_ON, 1), A(MP_DRV_DRIVE, 0.3f), A(MP_V_PAN, 0.6f), A(MP_FXSEND, 0), E };
static const ud_set_t S_WHIP[] = {           /* OSC 2 synced to OSC 1, ENV 1 sweeping its pitch */
    A(MP_V_MODE, VM_SOLO), A(MP_SYNC, SY_2TO1), A(MP_O2_WAVE, W_SAW), A(MP_MX_O1, 0.0f), A(MP_MX_O2, 0.6f),
    A(MP_OSC_TGT, TG_2), A(MP_PM_SRC, PM_ENV1), A(MP_PITCHMOD, 0.82f), E1A(0.0f, 0.5f, 0.1f, 0.4f),
    A(MP_CUTOFF, 0.5f), A(MP_F_ENV, 0.72f), E2A(0.0f, 0.62f, 0.8f, 0.4f), A(MP_FXSEND, 0.1f), E };
static const ud_set_t S_FMCOLLAR[] = {       /* both sines crossing each other, the filter's FM from OSC 2 */
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SINE), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.5f), A(MP_MX_O2, 0.3f),
    A(MP_OSC_TGT, TG_BOTH), A(MP_PM_SRC, PM_CROSS), A(MP_PITCHMOD, 0.78f),
    A(MP_CUTOFF, 0.42f), A(MP_RES, 0.35f), A(MP_F_SRC, FS_OSC2), A(MP_F_OSC2, 0.75f),
    A(MX_SRC(0), SRC_ENV1), A(MX_DST(0), DST_E1CUT), A(MX_AMT(0), 0.85f), E1A(0.0f, 0.52f, 0.2f, 0.4f), E2A(0.0f, 0.6f, 0.9f, 0.4f), E };
static const ud_set_t S_ACID[] = {           /* a squelchy line: one saw, type 2 resonance high, gliding */
    A(MP_V_MODE, VM_LEGATO), A(MP_PORTA, 0.25f), A(MP_O1_WAVE, W_SAW), A(MP_MX_O1, 0.6f),
    A(MP_CUTOFF, 0.3f), A(MP_RES, 0.82f), A(MP_RESTYPE, RES_2), A(MP_F_ENV, 0.84f), A(MP_KTRK, KT_HALF), A(MP_VEL_FENV, 0.8f),
    E1A(0.0f, 0.48f, 0.05f, 0.4f), E2A(0.0f, 0.6f, 0.9f, 0.3f), A(MP_DRV_ON, 1), A(MP_DRV_MODE, DRV_CLIP), A(MP_DRV_DRIVE, 0.4f),
    A(MP_FXSEND, 0.25f), G(P_FX_BAL, 0.15f), E };

/* --------------------------------------------------------------------- LEADS --- */
static const ud_set_t S_HEELS[] = {
    A(MP_V_MODE, VM_LEGATO), A(MP_PORTA, 0.3f), A(MP_SYNC, SY_2TO1), A(MP_O2_WAVE, W_SAW), A(MP_O2_TUNE, 0.86f), A(MP_MX_O2, 0.55f),
    A(MP_MX_O1, 0.3f), A(MP_OSC_TGT, TG_2), A(MP_PM_SRC, PM_ENV1), A(MP_PITCHMOD, 0.68f), E1A(0.0f, 0.62f, 0.3f, 0.55f),
    A(MP_CUTOFF, 0.66f), A(MP_RES, 0.2f), A(MP_L2_PITCH, 0.3f), A(MP_FXSEND, 0.45f), G(P_FX_BAL, 0.35f), E };
static const ud_set_t S_CRACK[] = {
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SQUARE), A(MP_DETUNE, 0.25f), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.45f), A(MP_O2_FINE, 0.57f),
    A(MP_CUTOFF, 0.55f), A(MP_RES, 0.4f), A(MP_F_ENV, 0.74f), E1A(0.0f, 0.55f, 0.35f, 0.5f),
    A(MP_L2_PITCH, 0.32f), A(MP_L2_VCF, 0.3f), A(MP_FXSEND, 0.4f), G(P_FX_BAL, 0.3f), E };
static const ud_set_t S_VOICELEAD[] = {
    A(MP_V_MODE, VM_LEGATO), A(MP_PORTA, 0.35f), A(MP_O1_WAVE, W_ALT1), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.3f), A(MP_O2_FINE, 0.55f),
    A(MP_FT_ST, FST_2PBP), A(MP_CUTOFF, 0.64f), A(MP_RES, 0.4f), A(MP_F_SRC, FS_LFO1), A(MP_F_LFO, 0.64f), A(MP_L1_RATE, 0.45f),
    A(MP_L1_DELAY, 0.6f), A(MP_CH_ON, 1), A(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.55f), E };
static const ud_set_t S_PADLOCK[] = {        /* recursive cross-mod, fuzz: a screamer */
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_SQUARE), A(MP_O2_TUNE, 0.79f), A(MP_MX_O2, 0.4f),
    A(MP_PM_SRC, PM_CROSS), A(MP_PITCHMOD, 0.7f), A(MP_OSC_TGT, TG_BOTH), A(MP_CUTOFF, 0.6f), A(MP_RES, 0.3f),
    A(MP_DRV_ON, 1), A(MP_DRV_MODE, DRV_FUZZ), A(MP_DRV_DRIVE, 0.5f), A(MP_DRV_TONE, 0.45f), A(MP_FXSEND, 0.35f), E };

/* --------------------------------------------------------------------- BRASS --- */
static const ud_set_t S_SATIN[] = {
    A(MP_O1_WAVE, W_SAW), A(MP_DETUNE, 0.22f), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.4f), A(MP_O2_FINE, 0.54f),
    A(MP_CUTOFF, 0.42f), A(MP_RES, 0.1f), A(MP_F_ENV, 0.8f), A(MP_KTRK, KT_FULL), E1A(0.52f, 0.66f, 0.5f, 0.55f),
    E2A(0.3f, 0.6f, 0.9f, 0.5f), A(MP_VEL_FENV, 0.5f), A(MP_CH_ON, 1), A(MP_FXSEND, 0.35f), E };
static const ud_set_t S_STEEL[] = {          /* two layers a fifth apart, both brassy */
    DUAL, A(MP_O1_WAVE, W_SAW), A(MP_CUTOFF, 0.44f), A(MP_F_ENV, 0.78f), E1A(0.45f, 0.62f, 0.5f, 0.5f), E2A(0.25f, 0.6f, 0.9f, 0.5f),
    A(MP_PAN, 0.38f), A(MP_FXSEND, 0.3f),
    B(MP_O1_WAVE, W_PULSE), B(MP_O1_TUNE, 1.0f), B(MP_CUTOFF, 0.46f), B(MP_F_ENV, 0.76f), E1B(0.48f, 0.62f, 0.5f, 0.5f),
    E2B(0.28f, 0.6f, 0.9f, 0.5f), B(MP_PAN, 0.62f), B(MP_LEVEL, 0.62f), B(MP_FXSEND, 0.3f), E };

/* ---------------------------------------------------------------------- ARPS --- */
static const ud_set_t S_CHAIN[] = {
    A(MP_A_ON, 1), A(MP_A_HOLD, 1), A(MP_A_MODE, AM_UP), A(MP_A_RANGE, 1), A(MP_A_DIV, DV_16),
    A(MP_O1_WAVE, W_SAW), A(MP_DETUNE, 0.2f), A(MP_CUTOFF, 0.45f), A(MP_RES, 0.38f), A(MP_F_ENV, 0.8f), E1A(0.0f, 0.5f, 0.0f, 0.45f),
    E2A(0.0f, 0.58f, 0.0f, 0.5f), A(MP_FXSEND, 0.45f), G(P_FX_BAL, 0.3f), G(P_DL_DIV, DV_8D), A(MP_CUTOFF, 0.56f), A(MP_MX_O1, 0.66f), E };
static const ud_set_t S_KNOT[] = {           /* two arpeggiators against each other: sixteenths and eighth triplets */
    DUAL, A(MP_A_ON, 1), A(MP_A_DIV, DV_16), A(MP_A_RANGE, 1), A(MP_O1_WAVE, W_SQUARE), A(MP_CUTOFF, 0.5f), A(MP_F_ENV, 0.78f),
    E1A(0.0f, 0.45f, 0.0f, 0.4f), E2A(0.0f, 0.5f, 0.0f, 0.45f), A(MP_PAN, 0.3f), A(MP_FXSEND, 0.35f),
    B(MP_A_ON, 1), B(MP_A_DIV, DV_8T), B(MP_A_MODE, AM_UPDN), B(MP_O1_WAVE, W_ALT3), B(MP_CUTOFF, 0.7f), E2B(0.0f, 0.62f, 0.0f, 0.55f),
    B(MP_PAN, 0.7f), B(MP_LEVEL, 0.7f), B(MP_FXSEND, 0.45f), G(P_FX_BAL, 0.35f), A(MP_MX_O1, 0.62f), B(MP_MX_O1, 0.62f), E };
static const ud_set_t S_CUFFS[] = {
    A(MP_A_ON, 1), A(MP_A_MODE, AM_RANDOM), A(MP_A_RANGE, 2), A(MP_A_DIV, DV_16), A(MP_A_GATE, 0.3f),
    A(MP_O1_WAVE, W_ALT3), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 1.0f), A(MP_MX_O2, 0.2f), A(MP_CUTOFF, 0.72f),
    E2A(0.0f, 0.55f, 0.0f, 0.5f), A(MP_FXSEND, 0.6f), G(P_FX_BAL, 0.35f), G(P_DL_FB, 0.5f), A(MP_MX_O1, 0.7f), A(MP_E2_D, 0.64f), E };

/* -------------------------------------------------------------- BELLS, PLUCKS --- */
static const ud_set_t S_BELLTOWER[] = {
    A(MP_O1_WAVE, W_ALT3), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.5f), A(MP_O2_FINE, 0.53f), A(MP_MX_O2, 0.25f),
    A(MP_PM_SRC, PM_CROSS), A(MP_PITCHMOD, 0.64f), A(MP_OSC_TGT, TG_1), A(MP_CUTOFF, 0.78f),
    E2A(0.0f, 0.86f, 0.0f, 0.86f), A(MP_V_PAN, 0.8f), A(MP_FXSEND, 0.6f), G(P_FX_BAL, 0.8f), G(P_RV_SIZE, 0.85f), E };
static const ud_set_t S_PLUCK[] = {
    A(MP_O1_WAVE, W_SAW), A(MP_DETUNE, 0.3f), A(MP_CUTOFF, 0.32f), A(MP_RES, 0.25f), A(MP_F_ENV, 0.86f), A(MP_KTRK, KT_FULL),
    E1A(0.0f, 0.52f, 0.0f, 0.5f), E2A(0.0f, 0.66f, 0.0f, 0.6f), A(MP_VEL_FENV, 0.6f), A(MP_V_PAN, 0.7f),
    A(MP_FXSEND, 0.45f), G(P_FX_BAL, 0.45f), A(MP_CUTOFF, 0.42f), A(MP_F_ENV, 0.88f), A(MP_MX_O1, 0.66f), A(MP_E2_D, 0.72f), A(MP_E1_D, 0.58f), E };
static const ud_set_t S_MALLET[] = {
    A(MP_O1_WAVE, W_TRI), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.5f), A(MP_MX_O2, 0.3f),
    A(MP_FT_ST, FST_2PLP), A(MP_CUTOFF, 0.66f), A(MP_RES, 0.3f), A(MP_KTRK, KT_FULL), E2A(0.0f, 0.6f, 0.0f, 0.55f),
    A(MP_FXSEND, 0.4f), G(P_FX_BAL, 0.75f), A(MP_CUTOFF, 0.74f), A(MP_RES, 0.2f), A(MP_MX_O1, 0.72f), A(MP_MX_O2, 0.45f), A(MP_E2_D, 0.66f), E };

/* ------------------------------------------------------------------ PERCUSSION --- */
static const ud_set_t S_KICK[] = {           /* a sine dropping fast in pitch */
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SINE), A(MP_MX_O1, 0.65f), A(MP_PM_SRC, PM_ENV1), A(MP_PITCHMOD, 0.86f), A(MP_OSC_TGT, TG_1),
    E1A(0.0f, 0.32f, 0.0f, 0.3f), A(MP_CUTOFF, 0.7f), A(MP_KTRK, KT_OFF), E2A(0.0f, 0.55f, 0.0f, 0.5f), A(MP_VEL_VCA, 0.5f),
    A(MP_DRV_ON, 1), A(MP_DRV_DRIVE, 0.3f), A(MP_MX_O1, 0.72f), E };
static const ud_set_t S_SNARE[] = {
    A(MP_O1_WAVE, W_NOISE), A(MP_O2_WAVE, W_TRI), A(MP_O2_TUNE, 1.0f), A(MP_MX_O2, 0.4f),
    A(MP_FT_ST, FST_1PLP), A(MP_CUTOFF, 0.68f), A(MP_RES, 0.2f), A(MP_KTRK, KT_OFF), A(MP_F_ENV, 0.66f), E1A(0.0f, 0.3f, 0.0f, 0.3f),
    E2A(0.0f, 0.48f, 0.0f, 0.45f), A(MP_FXSEND, 0.25f), G(P_FX_BAL, 0.9f), A(MP_MX_O1, 0.8f), A(MP_CUTOFF, 0.74f), A(MP_RES, 0.1f), A(MP_E2_D, 0.54f), A(MP_MX_O2, 0.55f), E };
static const ud_set_t S_CHIMES[] = {         /* LFO 1 at HF TRK as a third oscillator, an octave and a fifth up */
    A(MP_O1_WAVE, W_SINE), A(MP_L1_WAVE, L1_HFTRK), A(MP_L1_MODE, LM_ONCE), A(MP_L1_RATE, 0.69f), A(MP_MX_O1, 0.45f),
    A(MP_CUTOFF, 0.8f), E2A(0.0f, 0.75f, 0.0f, 0.75f), A(MP_V_PAN, 0.8f), A(MP_FXSEND, 0.55f), G(P_FX_BAL, 0.6f), E };

/* ----------------------------------------------------------------- PLAY MODES --- */
static const ud_set_t S_SPLITP[] = {         /* ULIS 2 a bass below C3, ULIS 1 a pad above */
    G(P_PLAYMODE, PLM_SPLIT), G(P_SPLIT, 0.33f),
    A(MP_DETUNE, 0.45f), A(MP_CUTOFF, 0.56f), A(MP_V_BIN, 1), E2A(0.55f, 0.7f, 0.9f, 0.78f), A(MP_CH_ON, 1), A(MP_FXSEND, 0.5f),
    B(MP_V_MODE, VM_SOLO), B(MP_O1_WAVE, W_SAW), B(MP_O2_WAVE, W_SQUARE), B(MP_MX_O2, 0.5f), B(MP_CUTOFF, 0.36f), B(MP_F_ENV, 0.8f),
    E1B(0.0f, 0.55f, 0.2f, 0.4f), E2B(0.0f, 0.6f, 0.85f, 0.38f), B(MP_FXSEND, 0), G(P_FX_BAL, 0.75f), E };
static const ud_set_t S_ONETWO[] = {         /* the first key a bass, the keys that follow a chord over it */
    G(P_PLAYMODE, PLM_ONETWO),
    A(MP_V_MODE, VM_SOLO), A(MP_O1_WAVE, W_SAW), A(MP_MX_O2, 0.5f), A(MP_O2_WAVE, W_SQUARE), A(MP_CUTOFF, 0.38f), A(MP_F_ENV, 0.78f),
    E1A(0.0f, 0.55f, 0.3f, 0.45f), A(MP_FXSEND, 0),
    B(MP_O1_WAVE, W_SQUARE), B(MP_WAVEPWM, 0.3f), B(MP_DETUNE, 0.3f), B(MP_CUTOFF, 0.55f), E2B(0.35f, 0.7f, 0.85f, 0.7f),
    B(MP_CH_ON, 1), B(MP_FXSEND, 0.5f), B(MP_LEVEL, 0.72f), G(P_FX_BAL, 0.7f), E };
static const ud_set_t S_ROTATE[] = {         /* each new note the other module: a pluck, a bell */
    G(P_PLAYMODE, PLM_ROTATE),
    A(MP_O1_WAVE, W_SAW), A(MP_CUTOFF, 0.38f), A(MP_F_ENV, 0.84f), E1A(0.0f, 0.5f, 0.0f, 0.5f), E2A(0.0f, 0.64f, 0.0f, 0.6f),
    A(MP_PAN, 0.3f), A(MP_FXSEND, 0.4f),
    B(MP_O1_WAVE, W_ALT3), B(MP_CUTOFF, 0.75f), E2B(0.0f, 0.7f, 0.0f, 0.7f), B(MP_PAN, 0.7f), B(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.4f), A(MP_CUTOFF, 0.46f), A(MP_MX_O1, 0.64f), B(MP_MX_O1, 0.64f), E };
static const ud_set_t S_CHAOS[] = {          /* CHAOS: either module, now and then a fifth or an octave away */
    G(P_PLAYMODE, PLM_CHAOS), G(P_RND_5UP, 0.35f), G(P_RND_8UP, 0.3f), G(P_RND_8DN, 0.2f), G(P_RND_5DN, 0.1f),
    A(MP_O1_WAVE, W_ALT4), A(MP_CUTOFF, 0.72f), E2A(0.0f, 0.7f, 0.0f, 0.7f), A(MP_PAN, 0.25f), A(MP_FXSEND, 0.55f),
    B(MP_O1_WAVE, W_SAW), B(MP_CUTOFF, 0.4f), B(MP_RES, 0.4f), B(MP_F_ENV, 0.84f), E1B(0.0f, 0.48f, 0.0f, 0.45f), E2B(0.0f, 0.6f, 0.0f, 0.55f),
    B(MP_PAN, 0.75f), B(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.4f), G(P_DL_FB, 0.45f), A(MP_MX_O1, 0.64f), B(MP_MX_O1, 0.64f), B(MP_CUTOFF, 0.48f), E };
static const ud_set_t S_RANDOM[] = {
    G(P_PLAYMODE, PLM_RANDOM), G(P_RND_ULIS, 0.4f),
    A(MP_O1_WAVE, W_SQUARE), A(MP_DETUNE, 0.3f), A(MP_CUTOFF, 0.5f), E2A(0.0f, 0.7f, 0.4f, 0.65f), A(MP_FXSEND, 0.35f),
    B(MP_O1_WAVE, W_ALT1), B(MP_V_BIN, 1), B(MP_CUTOFF, 0.6f), E2B(0.2f, 0.7f, 0.6f, 0.7f), B(MP_FXSEND, 0.5f), E };
static const ud_set_t S_CASCADE[] = {        /* ULIS 1 a cross-modulated tone, fed into ULIS 2's phase shifter and low-pass */
    G(P_PLAYMODE, PLM_CASCADE),
    A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_SINE), A(MP_O2_TUNE, 0.79f), A(MP_MX_O2, 0.4f), A(MP_PM_SRC, PM_CROSS), A(MP_PITCHMOD, 0.7f),
    A(MP_CUTOFF, 0.8f),
    B(MP_MX_O1, 0.0f), B(MP_MX_EXT, 0.62f), B(MP_ROUTE, RT_SERIES), B(MP_FT_SER, FSE_PS_2LP), B(MP_CUTOFF, 0.5f), B(MP_RES, 0.55f),
    B(MP_F_SRC, FS_LFO1), B(MP_F_LFO, 0.75f), B(MP_L1_RATE, 0.3f), E2B(0.1f, 0.6f, 0.9f, 0.6f), B(MP_FXSEND, 0.4f), E };
static const ud_set_t S_PHASER[] = {         /* two phase shifters in series, LFO 1 sweeping */
    A(MP_O1_WAVE, W_SAW), A(MP_DETUNE, 0.35f), A(MP_ROUTE, RT_SERIES), A(MP_FT_SER, FSE_PS_PS), A(MP_CUTOFF, 0.55f), A(MP_RES, 0.6f),
    A(MP_F_SRC, FS_LFO1), A(MP_F_LFO, 0.82f), A(MP_L1_RATE, 0.25f), E2A(0.4f, 0.7f, 0.9f, 0.75f), A(MP_CH_ON, 1),
    A(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.8f), E };
static const ud_set_t S_DELTA[] = {          /* the two cores two octaves apart, ENV 1 pulling both */
    A(MP_V_BIN, 1), A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_SAW), A(MP_MX_O2, 0.45f), A(MP_O2_FINE, 0.6f), A(MP_DETUNE, 0.4f),
    A(MP_DELTA, 0.85f), A(MP_CUTOFF, 0.45f), A(MP_RES, 0.55f), A(MP_F_ENV, 0.78f), E1A(0.4f, 0.8f, 0.3f, 0.75f), E2A(0.3f, 0.7f, 0.9f, 0.75f),
    A(MX_SRC(0), SRC_LFO1), A(MX_DST(0), DST_DELTA), A(MX_AMT(0), 0.7f), A(MP_L1_RATE, 0.2f),
    A(MP_FXSEND, 0.5f), G(P_FX_BAL, 0.75f), E };
static const ud_set_t S_LOOPENV[] = {        /* ENV 1 looping: the filter pumps while the key is held */
    A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W_SQUARE), A(MP_MX_O2, 0.4f), A(MP_DETUNE, 0.25f),
    A(MP_CUTOFF, 0.36f), A(MP_RES, 0.5f), A(MP_F_ENV, 0.82f), A(MP_E1_MODE, EM_LOOP), E1A(0.25f, 0.45f, 0.1f, 0.5f),
    A(MX_SRC(0), SRC_AT), A(MX_DST(0), DST_E1DEC), A(MX_AMT(0), 0.3f), E2A(0.1f, 0.7f, 0.9f, 0.6f),
    A(MP_FXSEND, 0.4f), G(P_FX_BAL, 0.3f), E };
static const ud_set_t S_DUNGEON[] = {        /* a sine drone under the keys, a dark saw over it */
    A(MP_O1_WAVE, W_SAW), A(MP_O2_WAVE, W2_SINE_DRONE), A(MP_O2_TUNE, 0.5f), A(MP_MX_O2, 0.5f), A(MP_DETUNE, 0.3f), A(MP_OSC_TGT, TG_1),
    A(MP_CUTOFF, 0.42f), A(MP_RES, 0.45f), A(MP_F_SRC, FS_LFO1), A(MP_F_LFO, 0.64f), A(MP_L1_RATE, 0.15f), A(MP_L1_WAVE, L1_NSINE),
    E2A(0.75f, 0.8f, 0.9f, 0.9f), A(MP_FXSEND, 0.65f), G(P_FX_BAL, 0.85f), G(P_RV_SIZE, 0.9f), A(MP_MX_O1, 0.42f), A(MP_MX_O2, 0.38f), E };

const ud_preset_t UD_LEGACY[] = {
    { "INIT", "INIT", S_INIT },
    { "VELVET DOMINA", "PAD", S_VELVET }, { "BINAURAL HAZE", "PAD", S_HAZE }, { "GLASS CATHEDRAL", "PAD", S_CATHEDRAL },
    { "SLOW BLOOM", "PAD", S_BLOOM }, { "CHOIR OF ONE", "PAD", S_CHOIR }, { "SILK STRINGS", "PAD", S_STRINGS },
    { "WARPED VELVET", "PAD", S_WARPED },
    { "DOMINO KEYS", "KEYS", S_DOMKEYS }, { "OBSIDIAN EP", "KEYS", S_OBSIDIAN }, { "LEATHER CLAV", "KEYS", S_CLAV },
    { "DRAWBAR NOIR", "KEYS", S_DRAWBAR }, { "TOY MECHANICS", "KEYS", S_TOYBOX },
    { "SUB DOMINANT", "BASS", S_SUBDOM }, { "STRAP BASS", "BASS", S_STRAP }, { "RUBBER WHIP", "BASS", S_WHIP },
    { "FM COLLAR", "BASS", S_FMCOLLAR }, { "ACID HEEL", "BASS", S_ACID },
    { "HIGH HEELS", "LEAD", S_HEELS }, { "WHIP CRACK", "LEAD", S_CRACK }, { "VELVET VOICE", "LEAD", S_VOICELEAD },
    { "SCREAMING PADLOCK", "LEAD", S_PADLOCK },
    { "SATIN BRASS", "BRASS", S_SATIN }, { "STEEL HORNS", "BRASS", S_STEEL },
    { "CHAIN REACTION", "ARP", S_CHAIN }, { "DOUBLE KNOT", "ARP", S_KNOT }, { "TICKING CUFFS", "ARP", S_CUFFS },
    { "BELL TOWER", "BELL", S_BELLTOWER }, { "PLUCKED SILK", "PLUCK", S_PLUCK }, { "MALLET ROOM", "PLUCK", S_MALLET },
    { "KICK ON LEATHER", "DRUM", S_KICK }, { "SNARE STRAP", "DRUM", S_SNARE }, { "HF CHIMES", "BELL", S_CHIMES },
    { "SPLIT PERSONALITY", "SPLIT", S_SPLITP }, { "ONE-TWO STEP", "PLAY", S_ONETWO }, { "REVOLVING DOOR", "PLAY", S_ROTATE },
    { "CHAOS GARDEN", "PLAY", S_CHAOS }, { "RANDOM RESTRAINT", "PLAY", S_RANDOM }, { "CASCADE COMPLEX", "PLAY", S_CASCADE },
    { "PHASER CATHEDRAL", "FX", S_PHASER }, { "DELTA SPREAD", "PAD", S_DELTA }, { "LOOPED ENVELOPE", "FX", S_LOOPENV },
    { "DRONE DUNGEON", "DRONE", S_DUNGEON },
};
const int UD_NLEGACY = (int)(sizeof UD_LEGACY / sizeof UD_LEGACY[0]);

/* the modules' LEVELs and FX SENDs, matched so that every performance plays about as loud as the next (measured by
 * tests/demo.c's phrase: the loudest 100 ms of it at the same level) */
static const float TRIM[][4] = {
    { 0.820f, 0.820f, 0.204f, 0.204f },
    { 0.896f, 0.783f, 0.615f, 0.671f },
    { 0.987f, 0.987f, 0.678f, 0.246f },
    { 0.879f, 0.879f, 0.769f, 0.220f },
    { 0.680f, 0.680f, 0.425f, 0.170f },
    { 0.962f, 0.962f, 0.722f, 0.240f },
    { 0.935f, 0.842f, 0.526f, 0.526f },
    { 0.925f, 0.925f, 0.694f, 0.231f },
    { 0.770f, 0.770f, 0.288f, 0.192f },
    { 0.889f, 0.889f, 0.334f, 0.222f },
    { 0.849f, 0.849f, 0.159f, 0.212f },
    { 0.537f, 0.537f, 0.168f, 0.134f },
    { 1.000f, 1.000f, 0.500f, 0.250f },
    { 0.999f, 0.999f, 0.000f, 0.249f },
    { 0.514f, 0.514f, 0.000f, 0.128f },
    { 1.000f, 1.000f, 0.125f, 0.250f },
    { 0.960f, 0.960f, 0.240f, 0.240f },
    { 0.784f, 0.784f, 0.245f, 0.196f },
    { 0.919f, 0.919f, 0.517f, 0.230f },
    { 0.856f, 0.856f, 0.428f, 0.214f },
    { 0.931f, 0.931f, 0.582f, 0.233f },
    { 0.404f, 0.404f, 0.177f, 0.101f },
    { 0.929f, 0.929f, 0.406f, 0.233f },
    { 0.839f, 0.651f, 0.315f, 0.315f },
    { 1.000f, 1.000f, 0.562f, 0.250f },
    { 1.000f, 0.875f, 0.438f, 0.562f },
    { 1.000f, 1.000f, 0.750f, 0.250f },
    { 0.945f, 0.945f, 0.709f, 0.237f },
    { 1.000f, 1.000f, 0.562f, 0.250f },
    { 0.897f, 0.897f, 0.448f, 0.224f },
    { 0.777f, 0.777f, 0.194f, 0.194f },
    { 1.000f, 1.000f, 0.312f, 0.250f },
    { 0.775f, 0.775f, 0.533f, 0.194f },
    { 0.812f, 0.812f, 0.508f, 0.000f },
    { 0.895f, 0.805f, 0.000f, 0.560f },
    { 1.000f, 1.000f, 0.500f, 0.625f },
    { 1.000f, 1.000f, 0.688f, 0.625f },
    { 1.000f, 1.000f, 0.438f, 0.625f },
    { 0.792f, 0.792f, 0.198f, 0.396f },
    { 0.725f, 0.725f, 0.453f, 0.181f },
    { 0.979f, 0.979f, 0.612f, 0.245f },
    { 0.946f, 0.946f, 0.473f, 0.237f },
    { 0.785f, 0.785f, 0.638f, 0.196f },
};

void ud_legacy_values(int i, float *out)
{
    for (int p = 0; p < UD_NPARAM; p++) out[p] = ud_param_info(p)->def;
    if (i < 0 || i >= UD_NLEGACY) return;
    for (const ud_set_t *s = UD_LEGACY[i].set; s->p >= 0; s++) out[s->p] = s->v;
    if (i < (int)(sizeof TRIM / sizeof TRIM[0])) {
        out[P1(MP_LEVEL)] = TRIM[i][0]; out[P2(MP_LEVEL)] = TRIM[i][1];
        out[P1(MP_FXSEND)] = TRIM[i][2]; out[P2(MP_FXSEND)] = TRIM[i][3];
    }
    /* (made with the envelope's shorter reach: the same sound on the longer one) */
    out[P1(MP_F_ENV)] = swtd_reach_upgrade(&ENV_REACH, out[P1(MP_F_ENV)]);
    out[P2(MP_F_ENV)] = swtd_reach_upgrade(&ENV_REACH, out[P2(MP_F_ENV)]);
}

/* the factory: the INIT PATCH and three SIGNATURE sounds to learn from (VELVET DOMINA pad, SATIN BRASS poly, SUB DOMINANT bass) -
 * the rest is the player's to make. LEGACY (UD_LEGACY): the old bank, kept as their own programs for players who had it
 * (written once to a Legacy folder), for the MPC and the tests. */
const ud_preset_t UD_PRESETS[] = {
    { "INIT PATCH", "INIT", S_INIT },
    { "VELVET DOMINA", "SIGNATURE", S_VELVET },
    { "SATIN BRASS", "SIGNATURE", S_SATIN },
    { "SUB DOMINANT", "SIGNATURE", S_SUBDOM },
};
const int UD_NPRESETS = 4;
static const int UD_PICK[4] = {0, 1, 22, 13};
void ud_preset_values(int i, float *out)
{
    ud_legacy_values(UD_PICK[i < 0 || i >= 4 ? 0 : i], out);
}
