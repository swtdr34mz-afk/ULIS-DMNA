/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The parameters: names, kinds and defaults (the INIT sound: ULIS 1 alone, one saw, the filter half open, ENV 2 an
 * organ-like gate). Tables only; the functions are in params.c. */
#include "ulis.h"

static const char *const C_W1[] = { "SINE", "SAW", "SQUARE", "PULSE", "TRI", "NOISE", "VOX", "ORGAN", "BELL", "GLASS", "REED", "DIGI" };
static const char *const C_W2[] = { "SINE", "SAW", "SQUARE", "PULSE", "TRI", "NOISE", "REED", "GLASS", "DIGI", "SQR DRONE", "SAW DRONE", "SINE DRONE" };
static const char *const C_SYNC[] = { "OFF", "2-1", "1-2" };
static const char *const C_TG[] = { "OSC 1", "BOTH", "OSC 2" };
static const char *const C_WM[] = { "MAN", "ENV 1", "LFO 1" };
static const char *const C_PM[] = { "ENV 1", "LFO 1", "CROSS" };
static const char *const C_KT[] = { "OFF", "HALF", "FULL" };
static const char *const C_FS[] = { "ENV 1", "LFO 1", "OSC 2" };
static const char *const C_RT[] = { "STEREO", "PARALLEL", "SERIES" };
static const char *const C_FST[] = { "4PLP", "2PLP", "1PLP", "3PHP", "2PHP", "1PHP", "4PBP", "2PBP", "4PAP", "4PS", "1PLP+3PHP", "3PLP+1PHP" };
static const char *const C_FPA[] = { "2PLP+2PLP", "1PLP+1PLP", "2PBP+2PBP", "4PBP+4PBP" };
static const char *const C_FSE[] = { "4PS>1PLP", "4PS>2PLP", "4PS>1PHP", "4PS>4PS", "1PLP>1PLP", "1PLP>1PHP" };
static const char *const C_RES[] = { "TYPE 1", "TYPE 2" };
static const char *const C_EM[] = { "NORMAL", "INVERT", "LOOP" };
static const char *const C_VS[] = { "ENV 2", "ENV 3", "ON/EXT" };
static const char *const C_L1[] = { "SINE", "SAW", "S&H", "SQUARE", "RAMP", "NOISE", "TRI", "NOISY SINE", "USER 1", "USER 2", "HF", "HF TRK" };
static const char *const C_LM[] = { "FREE", "ONCE / OSC 1", "RST / OSC 2" };
static const char *const C_L2W[] = { "TRI", "SAW", "S&H", "SQUARE", "RAMP", "NOISE" };
static const char *const C_L2T[] = { "MW", "AT & MW", "ON" };
static const char *const C_VM[] = { "POLY 1", "SOLO", "LEGATO", "UNISON", "POLY 2" };
static const char *const C_UN[] = { "LEVEL 1", "LEVEL 2", "OCTAVE", "FIFTH", "MAJOR" };
static const char *const C_AM[] = { "UP", "DOWN", "UP+DOWN", "UP+DOWN 2", "RANDOM", "AS PLAYED", "CHORD" };
static const char *const C_AR[] = { "1", "2", "3", "4" };
static const char *const C_DIV[] = { "1/32", "1/32.", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.", "1/4T", "1/4",
                                     "1/4.", "1/2T", "1/2", "1/2.", "1/1T", "1/1" };
static const char *const C_SW[] = { "0%", "25%", "50%", "75%", "100%" };
static const char *const C_SRC[] = { "OFF", "OSC 2", "LFO 1", "LFO 2", "ENV 1", "ENV 2", "VELOCITY", "AFTERTOUCH",
                                     "EXPRESSION", "ENV FOLLOW", "NOTE" };
static const char *const C_DST[] = { "OFF", "LFO 1 RATE", "CUTOFF", "D-CUTOFF", "ENV1>CUTOFF", "ENV 1 DEPTH", "LFO 1 DEPTH",
                                     "OSC2>OSC1", "OSC 1 WAVE", "OSC 1 MIX", "OSC 2 MIX", "RESONANCE", "ENV 1 DECAY",
                                     "DELAY TIME", "VCA LEVEL", "ENV 1 ATTACK" };
static const char *const C_DRV[] = { "TUBE", "CLIP", "FUZZ" };
static const char *const C_BEND[] = { "0", "1", "2", "3", "4", "5", "7", "12" };
static const char *const C_PLM[] = { "SINGLE", "DUAL", "SPLIT", "ONE-TWO", "ROTATE", "RANDOM", "CHAOS", "CASCADE" };
static const char *const C_SEL[] = { "ULIS 1", "ULIS 2" };
static const char *const C_DLM[] = { "STEREO", "PING-PONG" };
static const char *const C_OCT[] = { "-2", "-1", "0", "+1", "+2" };
static const char *const C_Q[] = { "ECO 1X", "HIGH 2X", "ULTRA 4X" };

#define K(n, d) { n, PK_KNOB, 0, d, 0 }
#define B(n, d) { n, PK_BIPOLAR, 0, d, 0 }
#define S(n, d) { n, PK_SWITCH, 2, d, 0 }
#define C(n, c, d) { n, PK_CHOICE, sizeof c / sizeof c[0], d, c }

#define SLOT(s) \
    [MX_SRC(s - 1)] = C("MATRIX " #s " SOURCE", C_SRC, SRC_OFF), \
    [MX_DST(s - 1)] = C("MATRIX " #s " DEST", C_DST, DST_OFF),   \
    [MX_AMT(s - 1)] = B("MATRIX " #s " AMOUNT", 0.5f)

/* one module's parameters; the host's names get "ULIS 1" / "ULIS 2" in front (params.c) */
const ud_param_t UD_PART_PARAMS[MP_COUNT] = {
    [MP_O1_WAVE] = C("OSC 1 WAVE", C_W1, W_SAW), [MP_O1_TUNE] = B("OSC 1 TUNE", 0.5f), [MP_O1_FINE] = B("OSC 1 FINE", 0.5f),
    [MP_O2_WAVE] = C("OSC 2 WAVE", C_W2, W_SAW), [MP_O2_TUNE] = B("OSC 2 TUNE", 0.5f), [MP_O2_FINE] = B("OSC 2 FINE", 0.5f),
    [MP_SYNC] = C("DDS SYNC", C_SYNC, SY_OFF),
    [MP_OSC_TGT] = C("MOD OSC", C_TG, TG_BOTH), [MP_DETUNE] = K("DETUNE", 0),
    [MP_WM_SRC] = C("WAVE/PWM SOURCE", C_WM, WM_MAN), [MP_WAVEPWM] = K("WAVE/PWM", 0),
    [MP_PM_SRC] = C("PITCH MOD SOURCE", C_PM, PM_LFO1), [MP_PITCHMOD] = B("PITCH MOD", 0.5f),
    [MP_MX_O1] = K("MIX OSC 1", 0.5f), [MP_MX_O2] = K("MIX OSC 2", 0), [MP_MX_EXT] = K("MIX EXT", 0),
    [MP_CUTOFF] = K("CUTOFF", 0.62f), [MP_RES] = K("RESONANCE", 0), [MP_KTRK] = C("KEYTRACK", C_KT, KT_HALF),
    [MP_F_SRC] = C("VCF MOD SOURCE", C_FS, FS_ENV1), [MP_F_ENV] = B("VCF MOD ENV 1", 0.5f), [MP_F_LFO] = B("VCF MOD LFO 1", 0.5f),
    [MP_F_OSC2] = B("VCF MOD OSC 2", 0.5f), [MP_DELTA] = B("D-CUTOFF", 0.5f), [MP_ROUTE] = C("VCF ROUTING", C_RT, RT_STEREO),
    [MP_FT_ST] = C("VCF TYPE STEREO", C_FST, FST_4PLP), [MP_FT_PAR] = C("VCF TYPE PARALLEL", C_FPA, FPA_2LP),
    [MP_FT_SER] = C("VCF TYPE SERIES", C_FSE, FSE_PS_2LP), [MP_RESTYPE] = C("RESONANCE TYPE", C_RES, RES_1),
    [MP_L1_WAVE] = C("LFO 1 WAVE", C_L1, L1_TRI), [MP_L1_MODE] = C("LFO 1 MODE", C_LM, LM_FREE),
    [MP_L1_RATE] = K("LFO 1 RATE", 0.5f), [MP_L1_DELAY] = K("LFO 1 DELAY", 0), [MP_L1_PHASE] = K("LFO 1 PHASE", 0.25f),
    [MP_L1_SYNC] = S("LFO 1 CLOCK SYNC", 0),
    [MP_E1_H] = K("ENV 1 HOLD", 0), [MP_E1_A] = K("ENV 1 ATTACK", 0), [MP_E1_D] = K("ENV 1 DECAY", 0.5f),
    [MP_E1_S] = K("ENV 1 SUSTAIN", 0.5f), [MP_E1_R] = K("ENV 1 RELEASE", 0.45f), [MP_E1_MODE] = C("ENV 1 MODE", C_EM, EM_NORMAL),
    [MP_E2_A] = K("ENV 2 ATTACK", 0), [MP_E2_D] = K("ENV 2 DECAY", 0.5f), [MP_E2_S] = K("ENV 2 SUSTAIN", 1),
    [MP_E2_R] = K("ENV 2 RELEASE", 0.4f), [MP_VCA_SRC] = C("VCA SOURCE", C_VS, VS_ENV2),
    [MP_E3_A] = K("ENV 3 ATTACK", 0), [MP_E3_D] = K("ENV 3 DECAY", 0.5f), [MP_E3_S] = K("ENV 3 SUSTAIN", 0.5f),
    [MP_E3_R] = K("ENV 3 RELEASE", 0.45f), [MP_E3_MODE] = C("ENV 3 MODE", C_EM, EM_NORMAL),
    [MP_VEL_VCA] = K("VELOCITY > VCA", 0.3f), [MP_VEL_FENV] = K("VELOCITY > ENV 1", 0.3f),
    [MP_BEND_PITCH] = C("BEND > PITCH", C_BEND, 2), [MP_BEND_VCF] = B("BEND > VCF", 0.5f),
    [MP_L2_WAVE] = C("LFO 2 WAVE", C_L2W, L2W_TRI), [MP_L2_TRIG] = C("LFO 2 TRIGGER", C_L2T, L2T_MW),
    [MP_L2_RATE] = K("LFO 2 RATE", 0.5f), [MP_L2_DELAY] = K("LFO 2 DELAY", 0), [MP_L2_RATEMOD] = K("LFO 2 RATE MOD", 0),
    [MP_L2_PITCH] = K("LFO 2 PITCH", 0.15f), [MP_L2_VCF] = K("LFO 2 VCF", 0), [MP_L2_VCA] = K("LFO 2 VCA", 0),
    [MP_L2_SYNC] = S("LFO 2 CLOCK SYNC", 0),
    [MP_V_MODE] = C("VOICE MODE", C_VM, VM_POLY1), [MP_V_UNI] = C("UNISON MODE", C_UN, UN_LEVEL2),
    [MP_V_BIN] = S("BINAURAL", 0), [MP_V_VAR] = K("VOICE VARIATION", 0.25f), [MP_V_PAN] = K("VOICE PAN", 0.3f),
    [MP_PORTA] = K("PORTAMENTO", 0),
    [MP_A_ON] = S("ARP ON", 0), [MP_A_HOLD] = S("HOLD", 0), [MP_A_MODE] = C("ARP MODE", C_AM, AM_UP),
    [MP_A_RANGE] = C("ARP RANGE", C_AR, 0), [MP_A_DIV] = C("ARP DIVISION", C_DIV, DV_16), [MP_A_SWING] = C("ARP SWING", C_SW, 0),
    [MP_A_GATE] = K("ARP GATE", 0.5f),
    SLOT(1), SLOT(2), SLOT(3), SLOT(4), SLOT(5), SLOT(6), SLOT(7),
    [MP_LEVEL] = K("LEVEL", 0.8f), [MP_PAN] = B("PAN", 0.5f), [MP_FXSEND] = K("FX SEND", 0.2f),
    [MP_DRV_ON] = S("DRIVER ON", 0), [MP_DRV_MODE] = C("DRIVER MODE", C_DRV, DRV_TUBE), [MP_DRV_TONE] = K("DRIVER TONE", 0.5f),
    [MP_DRV_DRIVE] = K("DRIVER DRIVE", 0.3f), [MP_DRV_MIX] = K("DRIVER MIX", 1.0f),
    [MP_CH_ON] = S("CHORUS ON", 0), [MP_CH_RATE] = K("CHORUS RATE", 0.3f), [MP_CH_DEPTH] = K("CHORUS DEPTH", 0.5f),
    [MP_CH_DELAY] = K("CHORUS DELAY", 0.4f), [MP_CH_MIX] = K("CHORUS MIX", 0.5f),
    [MP_EQ_LOW] = B("EQ LOW", 0.5f), [MP_EQ_MID] = B("EQ MID", 0.5f), [MP_EQ_MIDF] = K("EQ MID FREQ", 0.5f),
    [MP_EQ_BW] = K("EQ MID WIDTH", 0.5f), [MP_EQ_HIGH] = B("EQ HIGH", 0.5f),
};

const ud_param_t UD_GLOBAL_PARAMS[UD_NPARAM - P_PLAYMODE] = {
#define G(p) [(p) - P_PLAYMODE]
    G(P_PLAYMODE) = C("PLAY MODE", C_PLM, PLM_SINGLE), G(P_SELECT) = C("ULIS SELECT", C_SEL, 0), G(P_SPLIT) = K("SPLIT POINT", 0.5f),
    G(P_RND_5UP) = K("RNDMZR FIFTH UP", 0.15f), G(P_RND_5DN) = K("RNDMZR FIFTH DOWN", 0.15f),
    G(P_RND_8UP) = K("RNDMZR OCTAVE UP", 0.2f), G(P_RND_8DN) = K("RNDMZR OCTAVE DOWN", 0.2f),
    G(P_RND_ULIS) = K("RNDMZR ULIS 1/2", 0.5f),
    G(P_TEMPO) = K("TEMPO", 0.4f),
    G(P_DL_DIV) = C("DELAY TIME", C_DIV, DV_8D), G(P_DL_FB) = K("DELAY FEEDBACK", 0.35f), G(P_DL_MODE) = C("DELAY MODE", C_DLM, DLM_PING),
    G(P_DL_DAMP) = K("DELAY DAMPING", 0.3f), G(P_FX_BAL) = K("DELAY/REVERB MIX", 0.5f),
    G(P_RV_SIZE) = K("REVERB SIZE", 0.55f), G(P_RV_DAMP) = K("REVERB DAMPING", 0.45f), G(P_RV_LOWCUT) = K("REVERB LOW CUT", 0.3f),
    G(P_RV_PRE) = K("REVERB PRE-DELAY", 0.1f), G(P_RV_WIDTH) = K("REVERB WIDTH", 1.0f),
    G(P_OCTAVE) = C("OCTAVE", C_OCT, 2), G(P_TRANSPOSE) = B("TRANSPOSE", 0.5f),
    G(P_QUALITY) = C("QUALITY", C_Q, Q_HIGH), G(P_VOLUME) = K("VOLUME", 0.7f),
#undef G
};
