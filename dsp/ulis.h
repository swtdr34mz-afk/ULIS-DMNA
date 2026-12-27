/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* ULIS-DMNA: an eight-voice, two-part binaural hybrid synthesizer, after the UDO DMNO (its owner's manual 1.3).
 *
 *   two modules  ULIS 1 and ULIS 2, identical, four voices each (two "super" voices with BINAURAL on: each a full
 *                left and a full right synth)
 *   oscillators  two per voice, each a centroid and six sister oscillators (DETUNE spreads them across the stereo
 *                field); SINE, SAW, SQUARE, PULSE, TRI, NOISE and single-cycle waves (OSC 1 six, OSC 2 three, and
 *                three drones that do not follow the keys); TUNE +-7 semitones and FINE; DDS SYNC 2-1 or 1-2
 *   modulators   to OSC 1, BOTH or OSC 2: DETUNE, WAVE/PWM (MAN, ENV 1, LFO 1), PITCH MOD (ENV 1, LFO 1, CROSS)
 *   VCF          the mixer (OSC 1, OSC 2, EXT; ULIS 2: ULIS 1 in CASCADE) with O.DRIVE past 7; two OTA cores per
 *                voice, STEREO, PARALLEL or SERIES with their curated types; RESONANCE type 1 (compensated) or 2;
 *                KEYTRACK OFF / HALF / FULL; MODULATION from ENV 1, LFO 1 or OSC 2; DELTA-CUTOFF
 *   LFO 1        per voice side: ten waves, HF (20 Hz .. 20 kHz) and HF TRK; FREE / ONCE / RST (HF: added to OSC 1
 *                or OSC 2); DELAY; the binaural PHASE
 *   envelopes    ENV 1 HADSR (NORMAL, INVERTED, LOOP), ENV 2 ADSR, ENV 3 ADSR; the VCA from ENV 2, ENV 3 or ON
 *   LFO 2        per module: PITCH, VCF, VCA; triggered by the mod wheel, aftertouch and mod wheel, or always on
 *   matrix       seven slots per module: ten sources, fifteen destinations
 *   voices       POLY 1, SOLO, LEGATO, UNISON (LEVEL 1, LEVEL 2, OCTAVE, FIFTH, MAJOR), POLY 2; voice variation
 *                and pan; portamento; an arpeggiator per module
 *   play modes   SINGLE, DUAL, SPLIT, ONE-TWO, ROTATE, RANDOM, CHAOS (with the Rndmzr!? odds), CASCADE
 *   effects      per module DRIVER, CHORUS and a three-band EQ, LEVEL, PAN and FX SEND; the shared DELAY and REVERB
 *
 * One ud_t is one instance: no globals (the wave tables are built once and only read). Parameters are floats in
 * their own units (a knob 0..1, a choice or a switch its index). All calls from one thread (the audio thread). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --------------------------------------------------------- one part's parameters --- */
/* as on the DMNO's panel, module by module; what its display holds after them */
enum {
    /* OSCILLATORS */
    MP_O1_WAVE, MP_O1_TUNE, MP_O1_FINE, MP_O2_WAVE, MP_O2_TUNE, MP_O2_FINE, MP_SYNC,
    /* the oscillator modulators: OSC 1 / BOTH / 2, DETUNE, WAVE/PWM (MAN, ENV 1, LFO 1), PITCH MOD (ENV 1, LFO 1, CROSS) */
    MP_OSC_TGT, MP_DETUNE, MP_WM_SRC, MP_WAVEPWM, MP_PM_SRC, MP_PITCHMOD,
    /* the mixer into the VCF */
    MP_MX_O1, MP_MX_O2, MP_MX_EXT,
    /* VCF */
    MP_CUTOFF, MP_RES, MP_KTRK, MP_F_SRC, MP_F_ENV, MP_F_LFO, MP_F_OSC2, MP_DELTA, MP_ROUTE, MP_FT_ST, MP_FT_PAR,
    MP_FT_SER, MP_RESTYPE,
    /* LFO 1 */
    MP_L1_WAVE, MP_L1_MODE, MP_L1_RATE, MP_L1_DELAY, MP_L1_PHASE, MP_L1_SYNC,
    /* ENV 1 (HADSR), ENV 2 (ADSR, the VCA), ENV 3 */
    MP_E1_H, MP_E1_A, MP_E1_D, MP_E1_S, MP_E1_R, MP_E1_MODE,
    MP_E2_A, MP_E2_D, MP_E2_S, MP_E2_R, MP_VCA_SRC,
    MP_E3_A, MP_E3_D, MP_E3_S, MP_E3_R, MP_E3_MODE,
    /* velocity, the bender */
    MP_VEL_VCA, MP_VEL_FENV, MP_BEND_PITCH, MP_BEND_VCF,
    /* LFO 2 (the performance section) */
    MP_L2_WAVE, MP_L2_TRIG, MP_L2_RATE, MP_L2_DELAY, MP_L2_RATEMOD, MP_L2_PITCH, MP_L2_VCF, MP_L2_VCA, MP_L2_SYNC,
    /* the voices, portamento */
    MP_V_MODE, MP_V_UNI, MP_V_BIN, MP_V_VAR, MP_V_PAN, MP_PORTA,
    /* the arpeggiator */
    MP_A_ON, MP_A_HOLD, MP_A_MODE, MP_A_RANGE, MP_A_DIV, MP_A_SWING, MP_A_GATE,
    /* the matrix: seven slots of source, destination, amount */
    MP_MX1_SRC, MP_MX1_DST, MP_MX1_AMT,
    MP_MX7_AMT = MP_MX1_SRC + 7 * 3 - 1,
    /* the mixer section */
    MP_LEVEL, MP_PAN, MP_FXSEND,
    /* the insert effects: DRIVER, CHORUS, EQ */
    MP_DRV_ON, MP_DRV_MODE, MP_DRV_TONE, MP_DRV_DRIVE, MP_DRV_MIX,
    MP_CH_ON, MP_CH_RATE, MP_CH_DEPTH, MP_CH_DELAY, MP_CH_MIX,
    MP_EQ_LOW, MP_EQ_MID, MP_EQ_MIDF, MP_EQ_BW, MP_EQ_HIGH,
    MP_COUNT
};
#define UD_NSLOT 7
#define MX_SRC(s) (MP_MX1_SRC + 3 * (s))
#define MX_DST(s) (MP_MX1_DST + 3 * (s))
#define MX_AMT(s) (MP_MX1_AMT + 3 * (s))

/* the parameters: ULIS 1's, ULIS 2's (the same at P2(p)), then the shared ones */
#define P1(p) (P_PART1 + (p))
#define P2(p) (P_PART2 + (p))
#define PP(m, p) ((m) ? P2(p) : P1(p))
enum {
    P_PART1 = 0,
    P_PART2 = P_PART1 + MP_COUNT,
    P_PLAYMODE = P_PART2 + MP_COUNT, P_SELECT, P_SPLIT,
    P_RND_5UP, P_RND_5DN, P_RND_8UP, P_RND_8DN, P_RND_ULIS,                                     /* Rndmzr!? */
    P_TEMPO,
    P_DL_DIV, P_DL_FB, P_DL_MODE, P_DL_DAMP, P_FX_BAL,                                           /* the delay */
    P_RV_SIZE, P_RV_DAMP, P_RV_LOWCUT, P_RV_PRE, P_RV_WIDTH,                                    /* the reverb */
    P_OCTAVE, P_TRANSPOSE, P_QUALITY, P_VOLUME,
    UD_NPARAM
};

enum { PK_KNOB, PK_BIPOLAR, PK_CHOICE, PK_SWITCH };
typedef struct {
    const char *name;                    /* "ULIS 1 OSC 1 WAVE" */
    uint8_t kind;
    uint8_t count;                       /* PK_CHOICE: the choices */
    float def;                           /* the default (INIT) */
    const char *const *choice;           /* PK_CHOICE: their names */
} ud_param_t;
extern const ud_param_t UD_PART_PARAMS[MP_COUNT];
extern const ud_param_t UD_GLOBAL_PARAMS[UD_NPARAM - P_PLAYMODE];
const ud_param_t *ud_param_info(int p);
float ud_param_max(int p);               /* 1 for a knob or a switch, count - 1 for a choice */
void ud_value_text(int p, float v, char *out, int len);   /* the value as the display shows it: "2.45 kHz" */
void ud_value_text_ex(int p, float v, const float *all, char *out, int len);   /* the same with all the values (0: unknown), for texts that hang on a switch */
void ud_lfo1_text(float v, int wave, char *out, int len); /* LFO 1's RATE for its WAVE (HF, HF TRK) */
const char *ud_param_label(int p);       /* the name without the part ("OSC 1 WAVE") */
int ud_param_part(int p);                /* 0 ULIS 1, 1 ULIS 2, -1 shared */

/* the choices */
enum { W_SINE, W_SAW, W_SQUARE, W_PULSE, W_TRI, W_NOISE, W_ALT1, W_ALT2, W_ALT3, W_ALT4, W_ALT5, W_ALT6, NW1 };
enum { W2_ALT1 = W_ALT1, W2_ALT2, W2_ALT3, W2_SQR_DRONE, W2_SAW_DRONE, W2_SINE_DRONE, NW2 };
enum { ALT_VOX, ALT_ORGAN, ALT_BELL, ALT_GLASS, ALT_REED, ALT_DIGI, NALT };
enum { SY_OFF, SY_2TO1, SY_1TO2 };                         /* 2-1: OSC 2 synced to OSC 1 */
enum { TG_1, TG_BOTH, TG_2 };
enum { WM_MAN, WM_ENV1, WM_LFO1 };
enum { PM_ENV1, PM_LFO1, PM_CROSS };
enum { KT_OFF, KT_HALF, KT_FULL };
enum { FS_ENV1, FS_LFO1, FS_OSC2 };
enum { RT_STEREO, RT_PARALLEL, RT_SERIES };
enum { FST_4PLP, FST_2PLP, FST_1PLP, FST_3PHP, FST_2PHP, FST_1PHP, FST_4PBP, FST_2PBP, FST_4PAP, FST_4PS,
       FST_1LP3HP, FST_3LP1HP, NFST };
enum { FPA_2LP, FPA_1LP, FPA_2BP, FPA_4BP, NFPA };
enum { FSE_PS_1LP, FSE_PS_2LP, FSE_PS_1HP, FSE_PS_PS, FSE_1LP_1LP, FSE_1LP_1HP, NFSE };
enum { RES_1, RES_2 };                                     /* 1: compensated, 2: the vintage polys' */
enum { EM_NORMAL, EM_INVERT, EM_LOOP };
enum { VS_ENV2, VS_ENV3, VS_ON };
enum { L1_SINE, L1_SAW, L1_SH, L1_SQUARE, L1_RAMP, L1_NOISE, L1_TRI, L1_NSINE, L1_USER1, L1_USER2, L1_HF, L1_HFTRK, NL1 };
enum { LM_FREE, LM_ONCE, LM_RST };                         /* in HF: FREE, OSC 1, OSC 2 */
enum { L2W_TRI, L2W_SAW, L2W_SH, L2W_SQUARE, L2W_RAMP, L2W_NOISE };
enum { L2T_MW, L2T_ATMW, L2T_ON };
enum { VM_POLY1, VM_SOLO, VM_LEGATO, VM_UNISON, VM_POLY2 };
enum { UN_LEVEL1, UN_LEVEL2, UN_OCTAVE, UN_FIFTH, UN_MAJOR };
enum { AM_UP, AM_DOWN, AM_UPDN, AM_UPDN2, AM_RANDOM, AM_PLAYED, AM_CHORD };
enum { SRC_OFF, SRC_OSC2, SRC_LFO1, SRC_LFO2, SRC_ENV1, SRC_ENV2, SRC_VEL, SRC_AT, SRC_EXPR, SRC_EFOLLOW, SRC_NOTE, NSRC };
enum { DST_OFF, DST_L1RATE, DST_CUTOFF, DST_DELTA, DST_E1CUT, DST_E1DEPTH, DST_L1DEPTH, DST_XMOD, DST_O1WAVE,
       DST_O1MIX, DST_O2MIX, DST_RES, DST_E1DEC, DST_DLTIME, DST_VCA, DST_E1ATK, NDST };
enum { DRV_TUBE, DRV_CLIP, DRV_FUZZ };
enum { DLM_STEREO, DLM_PING };
enum { PLM_SINGLE, PLM_DUAL, PLM_SPLIT, PLM_ONETWO, PLM_ROTATE, PLM_RANDOM, PLM_CHAOS, PLM_CASCADE, NPLM };
enum { Q_ECO, Q_HIGH, Q_ULTRA, NQ };                       /* the voices at 1x, 2x, 4x */
/* clock divisions, the delay's (the arpeggiator uses 1/1 .. 1/32) */
enum { DV_32, DV_32D, DV_16T, DV_16, DV_16D, DV_8T, DV_8, DV_8D, DV_4T, DV_4, DV_4D, DV_2T, DV_2, DV_2D, DV_1T, DV_1, NDV };

/* ----------------------------------------------------------------- the engine --- */
typedef struct ud ud_t;
ud_t *ud_new(float sample_rate);
void ud_free(ud_t *u);
void ud_set_rate(ud_t *u, float sample_rate);   /* (silences) */
void ud_param(ud_t *u, int p, float v);
float ud_get(const ud_t *u, int p);

void ud_note_on(ud_t *u, int note, float vel);   /* a MIDI note, vel 0..1 */
void ud_note_off(ud_t *u, int note);
void ud_sustain(ud_t *u, int on);
#define UD_VOICES 8                              /* (four for each ULIS) */
void ud_voice_limit(ud_t *u, int n);             /* never more voices than n at once (UD_VOICES: no limit) */
void ud_bend(ud_t *u, float v);                  /* -1..1 */
void ud_modwheel(ud_t *u, float v);              /* 0..1 */
void ud_pressure(ud_t *u, float v);              /* 0..1 */
void ud_brightness(ud_t *u, float v);            /* CC 74, 0..1: moves both cutoffs around their knobs (0.5: none) */
void ud_expression(ud_t *u, float v);            /* CC 11, 0..1: the matrix's EXPRESSION */
/* the host's transport, each block: its tempo, where it is (quarter notes) and whether it plays */
void ud_transport(ud_t *u, float bpm, double ppq, int playing);
void ud_offline(ud_t *u, int on);
void ud_all_off(ud_t *u);
/* n samples; in_l / in_r: the audio input (the IN knobs), or 0 */
void ud_render(ud_t *u, const float *in_l, const float *in_r, float *l, float *r, int n);

/* for the panel */
int ud_voices(const ud_t *u, int part, int *notes);   /* the notes the part's voices play (-1: free); returns the count */
float ud_env(const ud_t *u, int part, int which);     /* the part's newest voice: ENV 1, 2, 3 */
float ud_lfo(const ud_t *u, int part, int which);     /* the module's LFO 1 (its newest voice) or LFO 2 */
float ud_level(const ud_t *u, int part);              /* the part's output level (a meter) */


/* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74) come
   on its channel; channel 1 stays for everything */
void ud_mpe(ud_t *u, int on);
void ud_note_on_ch(ud_t *u, int note, float vel, int ch);   /* ch: 1..16 (0: none) */
void ud_bend_ch(ud_t *u, float v, int ch);
void ud_pressure_ch(ud_t *u, float v, int ch);
void ud_slide(ud_t *u, int ch, float v);

#ifdef __cplusplus
}
#endif
