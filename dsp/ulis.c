/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* ULIS-DMNA's engine (see ulis.h). Each voice: two oscillators (each a centroid and six sisters, spread across the
 * stereo field), the mixer with its overdrive and the two filter cores run oversampled; the envelopes, the LFOs, the
 * matrix, portamento and the arpeggiators run once a sample at the output rate. A voice with BINAURAL on is two of
 * everything up to the VCA: a left and a right synth, each its own oscillators, phases and LFO.
 *
 * The sound, as the DMNO's: the oscillators clean and precise (digital, alias-free: their life comes from DETUNE, the
 * stereo field and VOICE VARIATION, not from wobble), the filter a warm analogue OTA pair, the mixer's O.DRIVE sweet
 * to heavy, everything wide. */
#include "ulis.h"
#include "EnvReach.h"
#include "curves.h"
#include "fx.h"
#include <math.h>
#include "swtd_out.h"
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265f
#define NV 4                     /* voices per part */
#define NSUP 7                   /* a SUPER oscillator: the centre and six sisters */
#define NHELD 16
#define WT_N 2048
#define WT_LEVELS 11

/* ------------------------------------------------------------------ helpers --- */
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float tanh_f(float x)      /* a cheap tanh (to +-1 by |x| = 3) */
{
    x = clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline float blamp(float t, float dt)
{
    if (t < dt) { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
    return 0.0f;
}
static inline uint32_t rnd(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
static inline float rndf(uint32_t *s) { return (float)(rnd(s) >> 8) * (2.0f / 16777216.0f) - 1.0f; }   /* -1..1 */
static inline float rnd01(uint32_t *s) { return (float)(rnd(s) >> 8) * (1.0f / 16777216.0f); }
static inline float fexp2(float x)       /* 2^x, to about 1e-4 */
{
    if (!(x == x)) x = 0.0f;                 /* (never a NaN into the bits) */
    x = clampf(x, -60.0f, 60.0f);
    float fl = floorf(x), f = x - fl;
    float p = 1.0f + f * (0.6951786f + f * (0.2261586f + f * 0.0780463f));
    union { float f; int32_t i; } u = { p };
    u.i += (int32_t)fl * (1 << 23);
    return u.f;
}
static inline float sin01(float p)       /* sin(2 pi p), p 0..1, a parabola pair (smooth enough for LFOs) */
{
    float x = (p < 0.5f ? p : p - 1.0f) * 2.0f;
    float y = 4.0f * x * (1.0f - fabsf(x));
    return y * (0.775f + 0.225f * fabsf(y));
}

static const float DIVQ[NDV] = { 0.125f, 0.1875f, 1.0f / 6.0f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f,
                                 4.0f / 3.0f, 2.0f, 3.0f, 8.0f / 3.0f, 4.0f };

/* the half-band decimators (polyphase IIR), 2 to 1 */
static const float HB_2[10] = { 0.035572986325f, 0.132792135946f, 0.268223042129f, 0.415490782908f, 0.554392021337f,
                                0.674172987728f, 0.772192382352f, 0.850958174092f, 0.915586680728f, 0.972370292771f };
static const float HB_4[5] = { 0.043751628948f, 0.165966743828f, 0.346406252508f, 0.569034401011f, 0.837719989175f };
typedef struct { float x[10], y[10]; } hb_t;
static inline float hb_down(hb_t *h, const float *c, int nc, float in0, float in1)
{
    float a = in1, b = in0;
    int i = 0;
    for (; i + 1 < nc; i += 2) {
        float t = (a - h->y[i]) * c[i] + h->x[i]; h->x[i] = a; h->y[i] = t; a = t;
        t = (b - h->y[i + 1]) * c[i + 1] + h->x[i + 1]; h->x[i + 1] = b; h->y[i + 1] = t; b = t;
    }
    if (i < nc) { float t = (a - h->y[i]) * c[i] + h->x[i]; h->x[i] = a; h->y[i] = t; a = t; }
    return 0.5f * (a + b);
}

/* ---------------------------------------------------------- the single-cycle waves --- */
/* the alternative waves (VOX, ORGAN, BELL, GLASS, REED, DIGI) as band-limited tables, one per octave: level L keeps
 * the harmonics up to 1024 >> L */
static float WT[NALT][WT_LEVELS][WT_N + 1];
static int wt_built = 0;
static void wt_build(void)
{
    if (wt_built) return;
    static float amp[NALT][1025];
    memset(amp, 0, sizeof amp);
    for (int n = 1; n <= 1024; n++) {
        float fn = (float)n;
        /* VOX: a buzz with formant humps */
        amp[ALT_VOX][n] = (1.0f / fn) * (0.35f + 2.6f * expf(-(fn - 4.0f) * (fn - 4.0f) / 3.0f)
                                         + 1.7f * expf(-(fn - 11.0f) * (fn - 11.0f) / 8.0f) + 0.6f * expf(-(fn - 24.0f) * (fn - 24.0f) / 30.0f));
        /* REED: the odd harmonics strong, the even ones weak (a clarinet's tube) */
        amp[ALT_REED][n] = (n & 1 ? 1.0f : 0.12f) / powf(fn, 0.9f) * (n > 18 ? 0.5f : 1.0f);
        /* DIGI: a thin fundamental and a bright band (an early wavetable's edge) */
        amp[ALT_DIGI][n] = (n == 1 ? 0.8f : 0.0f) + (n >= 6 && n <= 22 ? 0.55f / sqrtf(fn - 4.0f) : 0.0f) + (n > 22 ? 0.4f / fn : 0.0f);
    }
    { static const int H[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 }; static const float A[] = { 1, 0.85f, 0.55f, 0.5f, 0.3f, 0.32f, 0.12f, 0.15f, 0.1f };
      for (size_t i = 0; i < sizeof H / sizeof H[0]; i++) amp[ALT_ORGAN][H[i]] = A[i]; }
    { static const int H[] = { 1, 2, 3, 5, 7, 9, 12, 15, 19, 24 }; static const float A[] = { 1, 0.12f, 0.55f, 0.48f, 0.34f, 0.36f, 0.26f, 0.2f, 0.14f, 0.1f };
      for (size_t i = 0; i < sizeof H / sizeof H[0]; i++) amp[ALT_BELL][H[i]] = A[i]; }
    { static const int H[] = { 1, 2, 4, 7, 11, 16, 23, 31 }; static const float A[] = { 1, 0.1f, 0.38f, 0.42f, 0.3f, 0.26f, 0.2f, 0.12f };
      for (size_t i = 0; i < sizeof H / sizeof H[0]; i++) amp[ALT_GLASS][H[i]] = A[i]; }
    /* (the sines from one table: sin(2 pi i n / N) is entry i n mod N; VOX's phases by sin(a + b) = sin a cos b +
       cos a sin b. The same sums as calling sin for every term, a hundred times quicker) */
    static double sn[WT_N];
    for (int i = 0; i < WT_N; i++) sn[i] = sin(2.0 * 3.14159265358979 * (double)i / (double)WT_N);
    for (int w = 0; w < NALT; w++)
        for (int L = 0; L < WT_LEVELS; L++) {
            int maxh = 1024 >> L, nh = 0;
            static int hn[1025]; static double ha[1025], hc[1025], hs[1025];
            for (int n = 1; n <= maxh; n++)
                if (amp[w][n] != 0.0f) {
                    double o = w == ALT_VOX ? 0.3 * n : 0.0;
                    hn[nh] = n; ha[nh] = amp[w][n]; hc[nh] = cos(o); hs[nh] = sin(o); nh++;
                }
            float peak = 0.0f;
            for (int i = 0; i < WT_N; i++) {
                double s = 0.0;
                for (int k = 0; k < nh; k++) {
                    int j = (i * hn[k]) & (WT_N - 1);
                    s += ha[k] * (sn[j] * hc[k] + sn[(j + WT_N / 4) & (WT_N - 1)] * hs[k]);
                }
                WT[w][L][i] = (float)s;
                if (fabsf((float)s) > peak) peak = fabsf((float)s);
            }
            for (int i = 0; i < WT_N; i++) WT[w][L][i] /= (peak > 0 ? peak : 1);
            WT[w][L][WT_N] = WT[w][L][0];
        }
    wt_built = 1;
}
static inline int wt_level(float dt)
{
    float maxh = 0.5f / (dt > 1e-7f ? dt : 1e-7f);
    int L = 0;
    while (L < WT_LEVELS - 1 && (float)(1024 >> L) > maxh) L++;
    return L;
}
static inline float wt_read(int w, int L, float p)
{
    float x = p * (float)WT_N;
    int i = (int)x;
    if (i >= WT_N) i = WT_N - 1;
    if (i < 0) i = 0;
    float f = x - (float)i;
    const float *t = WT[w][L];
    return t[i] + (t[i + 1] - t[i]) * f;
}

/* ------------------------------------------------------------------- the modules --- */
enum { ES_IDLE, ES_HOLD, ES_ATTACK, ES_DECAY, ES_SUSTAIN, ES_RELEASE };
typedef struct { int stage; float lvl, t; } env_t;
typedef struct { float y[4], t[4], hp, lpf; } core_t;

typedef struct {
    int active, gate, note, age;
    float vel, pitch, target;
    float uoff, upan;                    /* unison: the voice's interval; its place in the stereo field */
    float ph1[2][NSUP], ph2[2][NSUP], hph[2];
    float o1c[2], o2c[2];                /* the oscillators' centroids' last outputs (CROSS, the filter's FM) */
    float nlp[2][2];
    core_t core[2];                      /* the two filter cores: A and B */
    env_t e1, e2, e3;
    float lph[2], lval[2], lsh[2], lsm[2], ltime, l2time;
    int ldone;
    float var[5], drift, driftv;         /* VOICE VARIATION: OSC 1, OSC 2, CUTOFF, the envelopes' times; the wander */
    hb_t hb[2][2];
    float out_l, out_r;
    float dlmod;
    uint32_t seed;
    int ch;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
    float mbend, mpress, mslide;
} voice_t;

typedef struct {
    voice_t v[NV];
    int age;
    int held[NHELD], nheld;              /* SOLO, LEGATO, UNISON: the keys in the order played */
    float hvel[NHELD];
    int hold[128];                       /* HOLD with the arpeggiator off: the notes held after their keys */
    int an[NHELD], nan;                  /* the arpeggiator's notes, in the order played */
    float avel[NHELD];
    int alatch_fresh;
    long astep;
    int aidx;
    int asound[NHELD * 4], nasound;
    int agate, arunning;
    double appq0;
    float l2ph, l2val, l2sh, l2raw;      /* LFO 2 */
    ins_t ins;
    float meter, dcx[2], dcy[2];   /* (the module's output AC-coupled, as the hardware's) */
} part_t;

typedef struct { uint8_t mask; int8_t note[2]; } route_t;

struct ud {
    float sr, osr;
    int os, offline;
    float p[UD_NPARAM], ps[UD_NPARAM];
    int ps_still;                          /* 1: the smoothed values reached their targets (nothing to smooth) */
    swtd_out_t out; float out_sr;        /* the output stage (swtd_out.h: warmth, high guard, limiter) */
    long quiet_n;                          /* samples in a row: no voice, no key, no input, the output under -120 dB */
    float smooth;
    part_t part[2];
    route_t route[128];
    int sus, sustained[128];
    int nkeys, rotate;
    int vlimit;                            /* VOICE LIMIT: never more voices than this at once (2 * NV: no limit) */
    float bendv, mw, at, cc74, expr, efol;
    int mpe, note_ch;                    /* MPE on; the channel of the note being started */
    float ch_bend[17], ch_press[17], ch_slide[17];   /* MPE: each channel's last (slide: around 0) */
    uint32_t seed;
    float host_bpm;
    double ppq;
    int host_playing;
    fx_t *fx;
    fx_params_t fxp;
    unsigned char kcount[128];   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned kagain[128];   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyclock;
};

/* ------------------------------------------------------------------ parameters --- */
static void set_os(ud_t *u)
{
    int q = (int)u->p[P_QUALITY];
    int os = q == Q_ECO ? 1 : q == Q_HIGH ? 2 : 4;
    if (u->offline && os < 4) os = 4;
    if (os != u->os) {
        u->os = os;
        u->osr = u->sr * (float)os;
        for (int m = 0; m < 2; m++) for (int i = 0; i < NV; i++) memset(u->part[m].v[i].hb, 0, sizeof u->part[m].v[i].hb);
    }
}

void ud_param(ud_t *u, int p, float v)
{
    if (p < 0 || p >= UD_NPARAM) return;
    const ud_param_t *d = ud_param_info(p);
    v = clampf(v, 0.0f, ud_param_max(p));
    u->p[p] = v;
    u->ps_still = 0;
    if (d->kind == PK_CHOICE || d->kind == PK_SWITCH) u->ps[p] = v;
    if (p == P_QUALITY) set_os(u);
}
float ud_get(const ud_t *u, int p) { return p >= 0 && p < UD_NPARAM ? u->p[p] : 0.0f; }

static void voice_reset(voice_t *v, int idx, int part)
{
    memset(v, 0, sizeof *v);
    v->seed = 0x9e3779b9u * (uint32_t)(idx + 1 + part * 7) + 12345u;
    v->note = -1;
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < NSUP; k++) { v->ph1[s][k] = rnd01(&v->seed); v->ph2[s][k] = rnd01(&v->seed); }
    for (int i = 0; i < 5; i++) v->var[i] = rndf(&v->seed);
    v->lph[0] = rnd01(&v->seed); v->lph[1] = v->lph[0];
}

void ud_set_rate(ud_t *u, float sr)
{
    u->sr = sr;
    u->os = 0;
    set_os(u);
    for (int m = 0; m < 2; m++) {
        part_t *P = &u->part[m];
        for (int i = 0; i < NV; i++) voice_reset(&P->v[i], i, m);
        P->nheld = P->nan = P->nasound = 0;
        memset(P->hold, 0, sizeof P->hold);
        ins_reset(&P->ins, sr);
    }
    memset(u->route, 0, sizeof u->route);
    memset(u->sustained, 0, sizeof u->sustained);
    u->nkeys = 0;
    u->smooth = 1.0f - expf(-1.0f / (0.012f * sr));
    u->ps_still = 0;
    if (u->fx) fx_set_rate(u->fx, sr);
}

ud_t *ud_new(float sr)
{
    wt_build();
    ud_t *u = (ud_t *)calloc(1, sizeof(ud_t));
    if (!u) return 0;
    u->seed = 0x2545f491u;
    u->cc74 = 0.5f;
    u->expr = 1.0f;
    u->fx = fx_new(sr);
    u->vlimit = 2 * NV;
    for (int i = 0; i < UD_NPARAM; i++) { u->p[i] = ud_param_info(i)->def; u->ps[i] = u->p[i]; }
    ud_set_rate(u, sr);
    return u;
}
void ud_free(ud_t *u) { if (u) { fx_free(u->fx); free(u); } }
void ud_offline(ud_t *u, int on) { if (u->offline != on) { u->offline = on; set_os(u); } }

void ud_bend(ud_t *u, float v) { u->bendv = clampf(v, -1, 1); }
void ud_modwheel(ud_t *u, float v) { u->mw = clampf(v, 0, 1); }
void ud_pressure(ud_t *u, float v) { u->at = clampf(v, 0, 1); }
void ud_brightness(ud_t *u, float v) { u->cc74 = clampf(v, 0, 1); }
void ud_expression(ud_t *u, float v) { u->expr = clampf(v, 0, 1); }
void ud_transport(ud_t *u, float bpm, double ppq, int playing)
{
    u->host_bpm = bpm;
    if (playing) u->ppq = ppq;
    u->host_playing = playing;
}

/* ------------------------------------------------------------------- envelopes --- */
static inline float coef(float seconds, float sr) { return 1.0f - expf(-1.0f / (fmaxf(seconds, 0.0002f) * sr)); }

static void env_gate(env_t *e, int on, float hold)
{
    if (on) { e->stage = hold > 0.0f ? ES_HOLD : ES_ATTACK; e->t = 0; }
    else if (e->stage != ES_IDLE) e->stage = ES_RELEASE;
}
/* an analog envelope: the attack aims past the top (a capacitor charging towards a higher voltage), so it is nearly
 * straight and ends with a snap; the decay and the release fall exponentially. LOOP: the attack and the decay repeat
 * (from and to the sustain level) while the key is held */
static float env_tick(env_t *e, float a, float h, float d, float s, float r, int mode, float sr)
{
    switch (e->stage) {
    case ES_HOLD:
        e->t += 1.0f / sr;
        if (e->t >= h) e->stage = ES_ATTACK;
        break;
    case ES_ATTACK:
        e->lvl += (1.25f - e->lvl) * coef(a / 1.6f, sr);
        if (e->lvl >= 1.0f) { e->lvl = 1.0f; e->stage = ES_DECAY; }
        break;
    case ES_DECAY: {
        float target = mode == EM_LOOP ? s * 0.98f - 0.02f : s;
        e->lvl += (target - e->lvl) * coef(d / 3.2f, sr);
        if (mode == EM_LOOP) { if (e->lvl <= s + 0.003f) e->stage = ES_ATTACK; }
        else if (fabsf(e->lvl - s) < 0.0003f) e->stage = ES_SUSTAIN;
        break;
    }
    case ES_SUSTAIN:
        e->lvl += (s - e->lvl) * 0.002f;
        break;
    case ES_RELEASE:
        e->lvl += (0.0f - e->lvl) * coef(r / 3.2f, sr);
        if (e->lvl < 0.00003f) { e->lvl = 0; e->stage = ES_IDLE; }
        break;
    default: break;
    }
    return e->lvl;
}

/* -------------------------------------------------------------------------- LFOs --- */
/* LFO 1's waves: SINE, TRI and NOISY SINE are bipolar; SAW, RAMP and SQUARE positive (0..1); S&H and NOISE random */
static float lfo1_wave(int w, float ph, float *sh, float *sm, int wrapped, uint32_t *seed)
{
    switch (w) {
    case L1_SINE: case L1_HF: case L1_HFTRK: return sin01(ph);
    case L1_SAW: return 1.0f - ph;
    case L1_SH: if (wrapped) *sh = rndf(seed); return *sh;
    case L1_SQUARE: return ph < 0.5f ? 1.0f : 0.0f;
    case L1_RAMP: return ph;
    case L1_NOISE: *sm += (rndf(seed) - *sm) * 0.02f; return clampf(*sm * 3.0f, -1, 1);
    case L1_TRI: return 1.0f - 4.0f * fabsf(ph - 0.5f);
    case L1_NSINE: return sin01(ph) * 0.85f + rndf(seed) * 0.15f;
    case L1_USER1: return wt_read(ALT_VOX, 4, ph);
    default: return wt_read(ALT_BELL, 4, ph);
    }
}

/* --------------------------------------------------------------------- the voices --- */
static inline int cascade(const ud_t *u) { return (int)u->p[P_PLAYMODE] == PLM_CASCADE; }
static int part_nv(const ud_t *u, int m)
{
    if (m == 1 && cascade(u)) m = 0;                           /* (ULIS 2 follows ULIS 1's voices in CASCADE) */
    int route = (int)u->p[PP(m, MP_ROUTE)], bin = u->p[PP(m, MP_V_BIN)] > 0.5f && route == RT_STEREO;
    int n = bin ? 2 : NV;
    /* VOICE LIMIT (of the eight): SINGLE has it for itself, every other mode shares it out; a key always sounds whole */
    int pm = (int)u->p[P_PLAYMODE], lim = pm == PLM_SINGLE ? u->vlimit : pm == PLM_CASCADE || m == 1 ? u->vlimit / 2 : (u->vlimit + 1) / 2;
    if (bin) lim /= 2;
    if (lim < 1) lim = 1;
    return n < lim ? n : lim;
}
static inline int binaural(const ud_t *u, int m)
{
    return u->p[PP(m, MP_V_BIN)] > 0.5f && (int)u->p[PP(m, MP_ROUTE)] == RT_STEREO;
}

static void voice_start(ud_t *u, int m, int idx, int note, float vel, int legato)
{
    part_t *P = &u->part[m];
    voice_t *v = &P->v[idx];
    const float *p = u->p + PP(m, 0);
    int was = v->active && (v->gate || v->e2.stage != ES_IDLE || v->e3.stage != ES_IDLE);
    v->active = 1;
    v->note = note;
    v->target = (float)note;
    if (!was || uc_porta(p[MP_PORTA]) <= 0.0f) v->pitch = v->target;
    v->vel = vel;
    v->age = ++P->age;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const int c_ = u->note_ch, own_ = u->mpe && c_ >= 2 && c_ <= 16;
        v->ch = c_;
        v->mbend = own_ ? u->ch_bend[c_] : 0.0f;
        v->mpress = own_ ? u->ch_press[c_] : 0.0f;
        v->mslide = own_ ? u->ch_slide[c_] : 0.0f;
    }
    v->gate = 1;
    if (!legato) {
        float hold = uc_hold(p[MP_E1_H]);
        env_gate(&v->e1, 1, hold); env_gate(&v->e2, 1, 0); env_gate(&v->e3, 1, 0);
        int lm = (int)p[MP_L1_MODE], lw = (int)p[MP_L1_WAVE];
        if (lw < L1_HF && lm != LM_FREE) { v->lph[0] = 0.0f; v->lph[1] = p[MP_L1_PHASE]; v->ldone = 0; }
        v->ltime = 0.0f;
        v->l2time = 0.0f;
        if (!was) for (int c = 0; c < 2; c++) memset(&v->core[c], 0, sizeof(core_t));
    }
    if (m == 0 && cascade(u)) voice_start(u, 1, idx, note, vel, legato);
}
static void voice_stop(ud_t *u, int m, int idx)
{
    voice_t *v = &u->part[m].v[idx];
    v->gate = 0;
    env_gate(&v->e1, 0, 0); env_gate(&v->e2, 0, 0); env_gate(&v->e3, 0, 0);
    if (m == 0 && cascade(u)) voice_stop(u, 1, idx);
}

/* UNISON: LEVEL 1 stacks, LEVEL 2 stacks and detunes, OCTAVE, FIFTH and MAJOR stack intervals */
static const float STACK[5][4] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 12, 0, 12 }, { 0, 7, 0, 7 }, { 0, 4, 7, 12 } };
static const float UDET[4] = { -0.11f, 0.11f, -0.05f, 0.05f };
static void mono_play(ud_t *u, int m, int note, float vel, int retrig)
{
    part_t *P = &u->part[m];
    int vm = (int)u->p[PP(m, MP_V_MODE)];
    int nv = part_nv(u, m);
    if (vm == VM_UNISON) {
        int un = (int)u->p[PP(m, MP_V_UNI)];
        for (int i = 0; i < nv; i++) {
            P->v[i].uoff = STACK[un][i] + (un == UN_LEVEL2 ? UDET[i] : 0.0f);
            P->v[i].upan = (i & 1) ? 1.0f : -1.0f;
            voice_start(u, m, i, note, vel, !retrig && P->v[i].gate);
        }
    } else {
        P->v[0].uoff = 0; P->v[0].upan = 0;
        voice_start(u, m, 0, note, vel, vm == VM_LEGATO && !retrig && P->v[0].gate);
    }
}
static void voices_on(ud_t *u, int m, int note, float vel)
{
    part_t *P = &u->part[m];
    int vm = (int)u->p[PP(m, MP_V_MODE)];
    if (m == 1 && cascade(u)) return;                          /* (ULIS 1's voices start ULIS 2's) */
    if (vm == VM_POLY1 || vm == VM_POLY2) {
        int nv = part_nv(u, m), best = -1;
        if (vm == VM_POLY2)                                    /* POLY 2: the overlapping releases cut short */
            for (int i = 0; i < nv; i++) if (P->v[i].active && !P->v[i].gate) { P->v[i].e2.lvl *= 0.5f; P->v[i].e3.lvl *= 0.5f; }
        for (int i = 0; i < nv; i++) if (P->v[i].active && P->v[i].note == note && !P->v[i].gate) best = i;   /* (the same key again) */
        if (best < 0) { int age = 1 << 30; for (int i = 0; i < nv; i++) if (!P->v[i].active && P->v[i].age < age) { age = P->v[i].age; best = i; } }
        if (best < 0) { int age = 1 << 30; for (int i = 0; i < nv; i++) if (!P->v[i].gate && P->v[i].age < age) { age = P->v[i].age; best = i; } }
        if (best < 0) { int age = 1 << 30; for (int i = 0; i < nv; i++) if (P->v[i].age < age) { age = P->v[i].age; best = i; } }
        P->v[best].uoff = 0;
        P->v[best].upan = (best & 1) ? 1.0f : -1.0f;
        voice_start(u, m, best, note, vel, 0);
        return;
    }
    int had = P->nheld > 0;
    for (int i = 0; i < P->nheld; i++) if (P->held[i] == note) { memmove(&P->held[i], &P->held[i + 1], sizeof(int) * (size_t)(P->nheld - i - 1)); memmove(&P->hvel[i], &P->hvel[i + 1], sizeof(float) * (size_t)(P->nheld - i - 1)); P->nheld--; break; }
    if (P->nheld == NHELD) { memmove(&P->held[0], &P->held[1], sizeof(int) * (NHELD - 1)); memmove(&P->hvel[0], &P->hvel[1], sizeof(float) * (NHELD - 1)); P->nheld--; }
    P->held[P->nheld] = note; P->hvel[P->nheld] = vel; P->nheld++;
    mono_play(u, m, note, vel, vm == VM_SOLO || !had);
}
static void voices_off(ud_t *u, int m, int note)
{
    part_t *P = &u->part[m];
    int vm = (int)u->p[PP(m, MP_V_MODE)];
    if (m == 1 && cascade(u)) return;
    if (vm == VM_POLY1 || vm == VM_POLY2) {
        for (int i = 0; i < NV; i++) if (P->v[i].gate && P->v[i].note == note) voice_stop(u, m, i);
        return;
    }
    int was_last = P->nheld > 0 && P->held[P->nheld - 1] == note, found = 0;
    for (int i = 0; i < P->nheld; i++) if (P->held[i] == note) found = 1;
    if (!found) {                           /* (a key held since before the patch went mono: its poly voice ends) */
        for (int i = 0; i < NV; i++) if (P->v[i].gate && P->v[i].note == note) voice_stop(u, m, i);
        return;
    }
    for (int i = 0; i < P->nheld; i++) if (P->held[i] == note) { memmove(&P->held[i], &P->held[i + 1], sizeof(int) * (size_t)(P->nheld - i - 1)); memmove(&P->hvel[i], &P->hvel[i + 1], sizeof(float) * (size_t)(P->nheld - i - 1)); P->nheld--; break; }
    if (!was_last) return;
    if (P->nheld > 0) mono_play(u, m, P->held[P->nheld - 1], P->hvel[P->nheld - 1], vm == VM_SOLO);
    else for (int i = 0; i < NV; i++) if (P->v[i].gate) voice_stop(u, m, i);
}

/* ------------------------------------------------------------------ the arpeggiator --- */
static inline int arp_on(const ud_t *u, int m) { return u->p[PP(m, MP_A_ON)] > 0.5f && !(m == 1 && cascade(u)); }
static void arp_release_sounding(ud_t *u, int m)
{
    part_t *P = &u->part[m];
    for (int i = 0; i < P->nasound; i++) voices_off(u, m, P->asound[i]);
    P->nasound = 0;
    P->agate = 0;
}
static int part_keys_down(const ud_t *u, int m)
{
    int n = 0;
    for (int k = 0; k < 128; k++) if ((u->route[k].mask >> m) & 1) n++;
    return n;
}
static void part_key_on(ud_t *u, int m, int note, float vel)
{
    part_t *P = &u->part[m];
    if (arp_on(u, m)) {
        if (P->alatch_fresh) { P->nan = 0; P->alatch_fresh = 0; }
        for (int i = 0; i < P->nan; i++) if (P->an[i] == note) return;
        if (P->nan < NHELD) { P->an[P->nan] = note; P->avel[P->nan] = vel; P->nan++; }
        if (!P->arunning) { P->arunning = 1; P->appq0 = u->ppq; P->astep = -1; P->aidx = -1; }
        return;
    }
    /* HOLD with the arpeggiator off: a new chord (no key of this module down) ends the held one */
    if (part_keys_down(u, m) <= 1)
        for (int k = 0; k < 128; k++) if (P->hold[k]) { P->hold[k] = 0; voices_off(u, m, k); }
    voices_on(u, m, note, vel);
}
static void part_key_off(ud_t *u, int m, int note)
{
    part_t *P = &u->part[m];
    int hold = u->p[PP(m, MP_A_HOLD)] > 0.5f;
    if (arp_on(u, m)) {
        if (hold) { if (part_keys_down(u, m) == 0) P->alatch_fresh = 1; return; }
        for (int i = 0; i < P->nan; i++) if (P->an[i] == note) { memmove(&P->an[i], &P->an[i + 1], sizeof(int) * (size_t)(P->nan - i - 1)); memmove(&P->avel[i], &P->avel[i + 1], sizeof(float) * (size_t)(P->nan - i - 1)); P->nan--; break; }
        if (P->nan == 0) { arp_release_sounding(u, m); P->arunning = 0; }
        voices_off(u, m, note);                /* (a voice the key started before the patch switched the arp on) */
        return;
    }
    if (hold) { P->hold[note & 127] = 1; return; }
    voices_off(u, m, note);
}

static int cmpint(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void arp_tick(ud_t *u, int m)
{
    part_t *P = &u->part[m];
    const float *p = u->p + PP(m, 0);
    if (!arp_on(u, m)) {
        if (P->nasound) arp_release_sounding(u, m);
        P->nan = 0; P->arunning = 0;
        if (p[MP_A_HOLD] < 0.5f) for (int k = 0; k < 128; k++) if (P->hold[k]) { P->hold[k] = 0; voices_off(u, m, k); }
        return;
    }
    if (!P->arunning || P->nan == 0) { if (P->nasound) arp_release_sounding(u, m); return; }
    double q = u->host_playing ? u->ppq : u->ppq - P->appq0;
    double divq = DIVQ[(int)p[MP_A_DIV]];
    double sw = 0.0833 * (double)(int)p[MP_A_SWING];           /* 0 .. 100 %: the off-beat up to a triplet's place */
    double pair = 2.0 * divq, base = floor(q / pair), pos = q - base * pair, second = divq * (1.0 + sw);
    long step = (long)base * 2 + (pos >= second ? 1 : 0);
    double in_step = pos >= second ? pos - second : pos, len = pos >= second ? pair - second : second;
    if (step != P->astep) {
        P->astep = step;
        arp_release_sounding(u, m);
        int nb = P->nan, base_n[NHELD];
        memcpy(base_n, P->an, sizeof(int) * (size_t)nb);
        int mode = (int)p[MP_A_MODE];
        if (mode != AM_PLAYED) qsort(base_n, (size_t)nb, sizeof(int), cmpint);
        int oct = (int)p[MP_A_RANGE] + 1;
        int seq[NHELD * 4], ns = 0;
        for (int o = 0; o < oct; o++) for (int i = 0; i < nb; i++) seq[ns++] = base_n[i] + 12 * o;
        float vel = P->avel[P->nan - 1];
        if (mode == AM_CHORD) {
            P->aidx = (P->aidx + 1) % oct;
            for (int i = 0; i < nb && P->nasound < NHELD * 4; i++) { int n = base_n[i] + 12 * P->aidx; voices_on(u, m, n, vel); P->asound[P->nasound++] = n; }
        } else {
            int idx = 0;
            if (mode == AM_RANDOM) idx = (int)(rnd(&u->seed) % (uint32_t)ns);
            else if ((mode == AM_UPDN || mode == AM_UPDN2) && ns > 1) {
                int period = mode == AM_UPDN ? 2 * ns - 2 : 2 * ns;
                P->aidx = (P->aidx + 1) % period;
                idx = mode == AM_UPDN ? (P->aidx < ns ? P->aidx : period - P->aidx) : (P->aidx < ns ? P->aidx : period - 1 - P->aidx);
            } else {
                P->aidx = (P->aidx + 1) % ns;
                idx = mode == AM_DOWN ? ns - 1 - P->aidx : P->aidx;
            }
            voices_on(u, m, seq[idx], vel);
            P->asound[P->nasound++] = seq[idx];
        }
        P->agate = 1;
    }
    if (P->agate && in_step >= len * (0.05 + 0.9 * p[MP_A_GATE])) arp_release_sounding(u, m);
}

/* ------------------------------------------------------------------- the play modes --- */
static void ud_note_off_k(ud_t *u, int note);
static void ud_note_on_k(ud_t *u, int note, float vel)
{
    if (note < 0 || note > 127) return;
    if (vel <= 0.0f) { ud_note_off_k(u, note); return; }
    if (u->route[note].mask) { u->sustained[note] = 0; ud_note_off_k(u, note); }
    u->sustained[note] = 0;
    int pm = (int)u->p[P_PLAYMODE];
    uint8_t mask = 1;
    int n = note;
    float p2 = u->p[P_RND_ULIS];
    switch (pm) {
    case PLM_SINGLE: mask = (int)u->p[P_SELECT] ? 2 : 1; break;
    case PLM_DUAL: mask = 3; break;
    case PLM_SPLIT: mask = note >= uc_split(u->p[P_SPLIT]) ? 1 : 2; break;   /* (the split note and up: ULIS 1) */
    case PLM_ONETWO: mask = u->nkeys == 0 ? 1 : 2; break;
    case PLM_ROTATE: mask = (u->rotate++ & 1) ? 2 : 1; break;
    case PLM_RANDOM: mask = rnd01(&u->seed) < p2 ? 2 : 1; break;
    case PLM_CHAOS: {
        mask = rnd01(&u->seed) < p2 ? 2 : 1;
        /* the curated note randomisation: a fifth or an octave up or down, each with its own odds */
        float r = rnd01(&u->seed), a = u->p[P_RND_5UP] * 0.5f, b = a + u->p[P_RND_5DN] * 0.5f;
        float c = b + u->p[P_RND_8UP] * 0.5f, d = c + u->p[P_RND_8DN] * 0.5f;
        int iv = r < a ? 7 : r < b ? -7 : r < c ? 12 : r < d ? -12 : 0;
        if (note + iv >= 0 && note + iv <= 127) n = note + iv;
        break;
    }
    case PLM_CASCADE: mask = 1; break;
    default: break;
    }
    u->route[note].mask = mask;
    u->route[note].note[0] = (int8_t)n;
    u->route[note].note[1] = (int8_t)n;
    u->nkeys++;
    if (mask & 1) part_key_on(u, 0, n, vel);
    if (mask & 2) part_key_on(u, 1, n, vel);
}
static void release_key(ud_t *u, int note)
{
    route_t r = u->route[note];
    if (!r.mask) return;
    u->route[note].mask = 0;
    if (r.mask & 1) part_key_off(u, 0, r.note[0]);
    if (r.mask & 2) part_key_off(u, 1, r.note[1]);
}
static void ud_note_off_k(ud_t *u, int note)
{
    if (note < 0 || note > 127 || !u->route[note].mask) return;
    if (u->sustained[note]) return;
    if (u->nkeys > 0) u->nkeys--;
    if (u->sus) { u->sustained[note] = 1; return; }
    release_key(u, note);
    /* the last key up: a voice still gated ends too - one started under the patch before a patch change (CASCADE ->
       SINGLE, poly -> mono ...), which the new patch's key-up does not reach; HOLD keeps its notes */
    if (u->nkeys == 0)
        for (int m = 0; m < 2; m++) {
            if (u->p[PP(m, MP_A_HOLD)] > 0.5f) continue;
            for (int i = 0; i < NV; i++) if (u->part[m].v[i].gate) voice_stop(u, m, i);
        }
}
void ud_voice_limit(ud_t *u, int n)
{
    n = n < 1 ? 1 : n > 2 * NV ? 2 * NV : n;
    if (n == u->vlimit) return;
    u->vlimit = n;
    for (int m = 0; m < 2; m++)                               /* (turned down while they sound: the voices above it let go) */
        for (int i = part_nv(u, m); i < NV; i++) if (u->part[m].v[i].gate) voice_stop(u, m, i);
}
void ud_sustain(ud_t *u, int on)
{
    u->sus = on;
    if (!on) for (int k = 0; k < 128; k++) if (u->sustained[k]) { u->sustained[k] = 0; release_key(u, k); }
}
void ud_all_off(ud_t *u)
{
    memset(u->kcount, 0, sizeof u->kcount);
    u->sus = 0;
    memset(u->sustained, 0, sizeof u->sustained);
    memset(u->route, 0, sizeof u->route);
    u->nkeys = 0;
    for (int m = 0; m < 2; m++) {
        part_t *P = &u->part[m];
        P->nheld = P->nan = P->nasound = 0;
        P->arunning = 0; P->agate = 0;
        memset(P->hold, 0, sizeof P->hold);
        for (int i = 0; i < NV; i++) { voice_t *v = &P->v[i]; v->gate = 0; env_gate(&v->e1, 0, 0); env_gate(&v->e2, 0, 0); env_gate(&v->e3, 0, 0); }
    }
}

/* --------------------------------------------------------------------- the filter core --- */
/* one OTA four-pole: four saturating stages and the resonance's feedback from the last; the output mixes the input and
 * the four stages (pole mixing, as in the Xpander family): low-, high-, band- and all-pass, the phase shifter */
enum { PT_LP4, PT_LP3, PT_LP2, PT_LP1, PT_HP3, PT_HP2, PT_HP1, PT_BP4, PT_BP2, PT_AP4, PT_PS4, PT_LP1HP3, PT_LP3HP1, NPT };
static const float PMIX[NPT][5] = {
    { 0, 0, 0, 0, 1 }, { 0, 0, 0, 1, 0 }, { 0, 0, 1, 0, 0 }, { 0, 1, 0, 0, 0 },
    { 1, -3, 3, -1, 0 }, { 1, -2, 1, 0, 0 }, { 1, -1, 0, 0, 0 },
    { 0, 0, 4, -8, 4 }, { 0, 2, -2, 0, 0 },
    { 1, -8, 24, -32, 16 }, { 1, -4, 12, -16, 8 },
    { 0, 4, -12, 12, -4 }, { 0, 0, 0, 3, -3 },
};
static const int ST_TYPE[NFST] = { PT_LP4, PT_LP2, PT_LP1, PT_HP3, PT_HP2, PT_HP1, PT_BP4, PT_BP2, PT_AP4, PT_PS4, PT_LP1HP3, PT_LP3HP1 };
static const int PA_TYPE[NFPA] = { PT_LP2, PT_LP1, PT_BP2, PT_BP4 };
static const int SE_TYPE[NFSE][2] = { { PT_PS4, PT_LP1 }, { PT_PS4, PT_LP2 }, { PT_PS4, PT_HP1 }, { PT_PS4, PT_PS4 }, { PT_LP1, PT_LP1 }, { PT_LP1, PT_HP1 } };

/* RESONANCE type 1: the feedback through a band-pass (its lows taken out), so the low end stays as the resonance
 * rises; type 2: the vintage polys' way, the lows thinning, the peak a little softer */
static inline float core_tick(core_t *c, float x, float a, float k, int type2, int pt)
{
    float fb = c->y[3];
    k *= (type2 ? 4.0f : 5.0f) * (1.0f + 1.35f * a);         /* (k 1: the edge of self-oscillation, at any cutoff) */
    float u;
    x += 2e-5f * (float)((int)(c->hp * 1e6f) & 7) - 7e-5f;  /* (an analogue noise floor: the resonance starts by itself) */
    if (type2) u = tanh_f(x * (1.0f + 0.12f * k) - tanh_f(k * fb * 0.8f) / 0.8f);
    else {
        c->lpf += (fb - c->lpf) * a * 0.2f;
        u = tanh_f(x * (1.0f + 0.32f * k) - k * (fb - c->lpf));
    }
    c->hp += 0.618034f; if (c->hp > 1.0f) c->hp -= 1.0f;
    c->y[0] += a * (u - c->t[0]); c->t[0] = tanh_f(c->y[0]);
    c->y[1] += a * (c->t[0] - c->t[1]); c->t[1] = tanh_f(c->y[1]);
    c->y[2] += a * (c->t[1] - c->t[2]); c->t[2] = tanh_f(c->y[2]);
    c->y[3] += a * (c->t[2] - c->t[3]); c->t[3] = tanh_f(c->y[3]);
    const float *mx = PMIX[pt];
    return mx[0] * u + mx[1] * c->y[0] + mx[2] * c->y[1] + mx[3] * c->y[2] + mx[4] * c->y[3];
}
static inline float core_coef(float hz, float osr)
{
    float w = PI_F * clampf(hz, 8.0f, 0.42f * osr) / osr;
    return 2.0f * w / (1.0f + 2.0f * w);
}

/* ---------------------------------------------------------------------- the oscillators --- */
/* the sisters: their detune (a fraction of DETUNE) and their place in the stereo field */
static const float SUP_DET[NSUP] = { 0.0f, -0.110f, 0.107f, -0.063f, 0.062f, -0.019f, 0.021f };
static const float SUP_PAN[NSUP] = { 0.0f, -1.0f, 1.0f, -0.62f, 0.62f, -0.28f, 0.28f };

typedef struct { int base, alt, drone; } wsel_t;
static wsel_t wsel1(int w) { wsel_t s = { w < W_ALT1 ? w : -1, w >= W_ALT1 ? w - W_ALT1 : -1, 0 }; return s; }
static wsel_t wsel2(int w)
{
    static const int ALT2[3] = { ALT_REED, ALT_GLASS, ALT_DIGI };
    wsel_t s = { -1, -1, 0 };
    if (w < W_ALT1) s.base = w;
    else if (w <= W2_ALT3) s.alt = ALT2[w - W_ALT1];
    else { s.drone = 1; s.base = w == W2_SQR_DRONE ? W_SQUARE : w == W2_SAW_DRONE ? W_SAW : W_SINE; }
    return s;
}

static inline float wave_base(int w, float p, float dt, float shape, float *nlp, uint32_t *seed, float nlpa)
{
    switch (w) {
    case W_SINE: return sinf(2.0f * PI_F * p);
    case W_SAW: return 2.0f * p - 1.0f - blep(p, dt);
    case W_SQUARE: case W_PULSE: {
        float pw = w == W_SQUARE ? 0.5f - 0.46f * shape : 0.25f - 0.23f * shape;
        float q = p + 1.0f - pw; q -= floorf(q);
        return (p < pw ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt) - (2.0f * pw - 1.0f);
    }
    case W_TRI: { float t = 1.0f - 4.0f * fabsf(p - 0.5f); float h = p + 0.5f; h -= floorf(h); return t + 4.0f * dt * (blamp(p, dt) - blamp(h, dt)); }
    default: { float x = rndf(seed); *nlp += (x - *nlp) * nlpa; return *nlp * (1.0f + 2.5f * shape); }
    }
}
/* one wave at phase p, WAVE/PWM crossfading to the neighbour (SINE > SAW > SQUARE; TRI > SINE; an alternative wave >
 * the next one); on SQUARE and PULSE it is the pulse width, on NOISE its colour */
static inline float wave(wsel_t w, float p, float dt, float shape, int lv, float *nlp, uint32_t *seed, float nlpa)
{
    if (w.alt >= 0) {
        float a = wt_read(w.alt, lv, p);
        if (shape < 0.002f) return a;
        return a + (wt_read((w.alt + 1) % NALT, lv, p) - a) * shape;
    }
    float a = wave_base(w.base, p, dt, shape, nlp, seed, nlpa);
    if (w.base == W_SQUARE || w.base == W_PULSE || w.base == W_NOISE || shape < 0.002f) return a;
    int nx = w.base == W_SINE ? W_SAW : w.base == W_SAW ? W_SQUARE : W_SINE;
    float b = wave_base(nx, p, dt, 0.0f, nlp, seed, nlpa);
    if (nx == W_SQUARE) b *= 0.8f;
    return a + (b - a) * shape;
}
/* one oscillator: the centroid and (with DETUNE up) its six sisters, detuned and spread; out: left, right, the
 * centroid alone; the centroid's wrap (for DDS SYNC) */
static inline void osc_run(float *ph, wsel_t w, float dt, float shape, float det, int lv, float *nlp, uint32_t *seed,
                           float nlpa, float mirror, float *ol, float *or_, float *oc, int *wrapped)
{
    int n = det > 0.002f && w.base != W_NOISE ? NSUP : 1;
    float L = 0.0f, R = 0.0f, spread = fminf(1.0f, det * 1.6f);
    for (int k = 0; k < n; k++) {
        float d = clampf(k ? dt * (1.0f + SUP_DET[k] * mirror * det * det * 0.55f) : dt, 1e-6f, 0.45f);
        float x = wave(w, ph[k], d, shape, lv, nlp, seed, nlpa);
        if (!k) { *oc = x; x *= 1.0f - 0.45f * det; L += x; R += x; }
        else {
            x *= 0.62f * det;
            float pan = SUP_PAN[k] * spread * mirror;
            L += x * (1.0f - fmaxf(0.0f, pan));
            R += x * (1.0f - fmaxf(0.0f, -pan));
        }
        ph[k] += d;
        if (ph[k] >= 1.0f) { ph[k] -= 1.0f; if (!k) *wrapped = 1; }
        if (!(ph[k] >= 0.0f && ph[k] < 1.0f)) ph[k] = 0.0f;   /* (a phase knocked out of 0..1 by a sync or a NaN) */
    }
    float g = n > 1 ? 1.0f / (1.0f + 1.25f * det) : 1.0f;
    *ol = L * g; *or_ = R * g;
}

/* ---------------------------------------------------------------- one voice, one sample --- */
typedef struct {
    float dt1[2], dt2[2], shape1, shape2, det1, det2, hfdt;
    wsel_t w1, w2;
    int lv1[2], lv2[2];
    float g1, g2, gx;
    float cutA, cutB, fm, k;
    int type2, route, ptA, ptB, bin, sync, hfto;
    float x12, x21;                      /* CROSS: OSC 2 into OSC 1, OSC 1 into OSC 2 */
} vparams_t;

/* the mixer's O.DRIVE: clean up to the middle, then warmer, then thick (an analogue summing stage driven into the VCF) */
static inline float odrive(float x)
{
    float ax = fabsf(x);
    if (ax < 0.9f) return x;
    float y = 0.9f + 0.55f * tanh_f((ax - 0.9f) * 1.8f);
    return (x > 0 ? y : -y * 0.97f);
}

static void voice_tick(ud_t *u, voice_t *v, const vparams_t *q, float ext_l, float ext_r, float *ol, float *or_)
{
    int os = u->os, sides = q->bin ? 2 : 1;
    float acc[2][4];
    float nlpa = 1.0f - expf(-2.0f * PI_F * 16000.0f / u->osr);
    for (int s = 0; s < os; s++) {
        float x[2] = { 0, 0 };
        float hf = 0.0f;
        if (q->hfto) {
            v->hph[0] += q->hfdt; if (v->hph[0] >= 1.0f) v->hph[0] -= 1.0f;
            hf = sinf(2.0f * PI_F * v->hph[0]);
        }
        for (int sd = 0; sd < sides; sd++) {
            /* CROSS: the other oscillator's output on this one's rate (never through zero, never past the Nyquist) */
            float d1 = clampf(q->dt1[sd] * (1.0f + q->x12 * 2.5f * v->o2c[sd]), 1e-6f, 0.45f);
            float d2 = clampf(q->dt2[sd] * (1.0f + q->x21 * 2.5f * v->o1c[sd]), 1e-6f, 0.45f);
            int wr1 = 0, wr2 = 0;
            float l1, r1, c1, l2, r2, c2;
            float mir = sd ? -1.0f : 1.0f;
            osc_run(v->ph1[sd], q->w1, d1, q->shape1, q->det1, q->lv1[sd], &v->nlp[sd][0], &v->seed, nlpa, mir, &l1, &r1, &c1, &wr1);
            if (q->sync == SY_2TO1 && wr1) for (int k = 0; k < NSUP; k++) v->ph2[sd][k] = v->ph1[sd][0] * (d2 / fmaxf(d1, 1e-9f));
            osc_run(v->ph2[sd], q->w2, d2, q->shape2, q->det2, q->lv2[sd], &v->nlp[sd][1], &v->seed, nlpa, -mir, &l2, &r2, &c2, &wr2);
            if (q->sync == SY_1TO2 && wr2) for (int k = 0; k < NSUP; k++) v->ph1[sd][k] = v->ph2[sd][0] * (d1 / fmaxf(d2, 1e-9f));
            v->o1c[sd] = c1; v->o2c[sd] = c2;
            if (q->hfto == 1) { l1 += hf; r1 += hf; }
            if (q->hfto == 2) { l2 += hf; r2 += hf; }
            if (sides == 2) {                                  /* BINAURAL: this side is its own synth, one ear */
                float a = sd ? r1 : l1, b = sd ? r2 : l2;
                x[sd] = odrive(a * q->g1 + b * q->g2 + (sd ? ext_r : ext_l) * q->gx);
            } else {
                x[0] = odrive(l1 * q->g1 + l2 * q->g2 + ext_l * q->gx);
                x[1] = odrive(r1 * q->g1 + r2 * q->g2 + ext_r * q->gx);
            }
        }
        float aA, aB;
        if (q->fm != 0.0f) { float f = fexp2(q->fm * 3.0f * v->o2c[0]); aA = core_coef(q->cutA * f, u->osr); aB = core_coef(q->cutB * f, u->osr); }
        else { aA = core_coef(q->cutA, u->osr); aB = core_coef(q->cutB, u->osr); }
        float L, R;
        if (q->route == RT_STEREO) {
            L = core_tick(&v->core[0], x[0] * 0.8f, aA, q->k, q->type2, q->ptA);
            R = core_tick(&v->core[1], x[1] * 0.8f, aB, q->k, q->type2, q->ptA);
        } else {
            float mono = 0.4f * (x[0] + x[1]);
            if (q->route == RT_PARALLEL) L = 0.62f * (core_tick(&v->core[0], mono, aA, q->k, q->type2, q->ptA) + core_tick(&v->core[1], mono, aB, q->k, q->type2, q->ptB));
            else L = core_tick(&v->core[1], core_tick(&v->core[0], mono, aA, q->k * 0.7f, q->type2, q->ptA), aB, q->k, q->type2, q->ptB);
            R = L;
        }
        acc[0][s] = L; acc[1][s] = R;
    }
    float out[2];
    for (int c = 0; c < 2; c++) {
        if (os == 1) out[c] = acc[c][0];
        else if (os == 2) out[c] = hb_down(&v->hb[c][0], HB_2, 10, acc[c][0], acc[c][1]);
        else {
            float a = hb_down(&v->hb[c][1], HB_4, 5, acc[c][0], acc[c][1]);
            float b = hb_down(&v->hb[c][1], HB_4, 5, acc[c][2], acc[c][3]);
            out[c] = hb_down(&v->hb[c][0], HB_2, 10, a, b);
        }
    }
    *ol = out[0]; *or_ = out[1];
}

static const int BENDST[8] = { 0, 1, 2, 3, 4, 5, 7, 12 };

/* one voice's modulations for this sample, and the sample (with its VCA and pan) */
static void voice_sample(ud_t *u, int m, voice_t *v, float in_l, float in_r, float bpm, float *L, float *R)
{
    part_t *P = &u->part[m];
    const float *p = u->ps + PP(m, 0), *pc = u->p + PP(m, 0);
    float sr = u->sr;
    float var = p[MP_V_VAR];
    float etm = 1.0f + var * 0.25f * v->var[4];
    /* the matrix: its sources (from the last sample) and destinations */
    float e1o = (int)pc[MP_E1_MODE] == EM_INVERT ? -v->e1.lvl : v->e1.lvl;
    float src[NSRC];
    src[SRC_OFF] = 0; src[SRC_OSC2] = v->o2c[0]; src[SRC_LFO1] = v->lval[0]; src[SRC_LFO2] = P->l2raw;
    src[SRC_ENV1] = e1o; src[SRC_ENV2] = v->e2.lvl; src[SRC_VEL] = v->vel; src[SRC_AT] = u->mpe && v->ch >= 2 ? v->mpress : u->at; src[SRC_EXPR] = u->expr;
    src[SRC_EFOLLOW] = u->efol; src[SRC_NOTE] = ((float)v->note - 60.0f) / 48.0f;
    float dst[NDST];
    memset(dst, 0, sizeof dst);
    for (int s = 0; s < UD_NSLOT; s++) {
        int sc = (int)pc[MX_SRC(s)], ds = (int)pc[MX_DST(s)];
        if (sc != SRC_OFF && ds != DST_OFF) dst[ds] += src[sc] * uc_bip(p[MX_AMT(s)]);
    }
    v->dlmod = dst[DST_DLTIME];
    /* the envelopes */
    float e3mode = (int)pc[MP_E3_MODE];
    env_tick(&v->e1, uc_time(p[MP_E1_A]) * etm * fexp2(dst[DST_E1ATK] * 4.0f), uc_hold(p[MP_E1_H]),
             uc_time(p[MP_E1_D]) * etm * fexp2(dst[DST_E1DEC] * 4.0f), p[MP_E1_S], uc_time(p[MP_E1_R]) * etm, (int)pc[MP_E1_MODE], sr);
    env_tick(&v->e2, uc_time(p[MP_E2_A]) * etm, 0, uc_time(p[MP_E2_D]) * etm, p[MP_E2_S], uc_time(p[MP_E2_R]) * etm, EM_NORMAL, sr);
    env_tick(&v->e3, uc_time(p[MP_E3_A]), 0, uc_time(p[MP_E3_D]), p[MP_E3_S], uc_time(p[MP_E3_R]), (int)e3mode, sr);
    int vsrc = (int)pc[MP_VCA_SRC];
    if (!v->gate && ((vsrc == VS_ENV2 && v->e2.stage == ES_IDLE) || (vsrc == VS_ENV3 && v->e3.stage == ES_IDLE))) {
        v->active = 0; *L = *R = 0; v->out_l = v->out_r = 0; return;
    }
    e1o = (int)pc[MP_E1_MODE] == EM_INVERT ? -v->e1.lvl : v->e1.lvl;
    float e3o = (int)e3mode == EM_INVERT ? 1.0f - v->e3.lvl : v->e3.lvl;
    float e1depth = 1.0f + dst[DST_E1DEPTH];
    /* LFO 1: a phase for each binaural side (PHASE apart), its DELAY fading it in */
    int bin = binaural(u, m);
    int lw = (int)pc[MP_L1_WAVE], lmode = (int)pc[MP_L1_MODE], hfmode = lw >= L1_HF;
    float rate;
    if (lw == L1_HFTRK) rate = uc_lfo1(p[MP_L1_RATE], lw) * 440.0f * fexp2((v->pitch - 69.0f) / 12.0f);
    else if (pc[MP_L1_SYNC] > 0.5f && !hfmode) rate = bpm / 60.0f / DIVQ[NDV - 1 - (int)lroundf(p[MP_L1_RATE] * (float)(NDV - 1))];
    else rate = uc_lfo1(p[MP_L1_RATE], lw);
    rate *= fexp2(dst[DST_L1RATE] * 4.0f);
    v->ltime += 1.0f / sr;
    float ldel = hfmode ? 0.0f : uc_hold(p[MP_L1_DELAY]);
    float fade = ldel <= 0.0f ? 1.0f : clampf((v->ltime - ldel * 0.5f) / (ldel * 0.5f), 0, 1);
    float ldepth = clampf(1.0f + dst[DST_L1DEPTH], 0, 2) * fade;
    for (int sd = 0; sd < (bin ? 2 : 1); sd++) {
        if (!hfmode && lmode == LM_ONCE && v->ldone) { v->lval[sd] = lfo1_wave(lw, 0.9999f, &v->lsh[sd], &v->lsm[sd], 0, &v->seed) * ldepth; continue; }
        int wr = 0;
        v->lph[sd] += rate / sr;
        if (v->lph[sd] >= 1.0f) { v->lph[sd] -= floorf(v->lph[sd]); wr = 1; if (lmode == LM_ONCE && sd == 0) v->ldone = 1; }
        v->lval[sd] = lfo1_wave(lw, v->lph[sd], &v->lsh[sd], &v->lsm[sd], wr, &v->seed) * ldepth;
    }
    if (!bin) v->lval[1] = v->lval[0];
    /* LFO 2 (the module's): its depth from the mod wheel, the aftertouch, or always; its DELAY per voice */
    int trig = (int)pc[MP_L2_TRIG];
    float gesture = trig == L2T_MW ? u->mw : trig == L2T_ATMW ? fmaxf(u->mw, u->at) : 1.0f;
    v->l2time += 1.0f / sr;
    float l2d = uc_hold(p[MP_L2_DELAY]);
    float l2 = P->l2val * gesture * (l2d <= 0.0f ? 1.0f : clampf(v->l2time / l2d, 0, 1));
    /* portamento: a constant rate (an octave in PORTAMENTO's time), so wider leaps take longer */
    float pt = uc_porta(p[MP_PORTA]);
    if (pt > 0.0f) {
        float step = 12.0f / (pt * sr), d = v->target - v->pitch;
        v->pitch += fabsf(d) <= step ? d : (d > 0 ? step : -step);
    } else v->pitch = v->target;
    /* VOICE VARIATION: each voice's oscillators and cutoff a little apart, and a slow wander */
    v->driftv += (rndf(&v->seed) - v->driftv) * (1.0f / (2.0f * sr));   /* (slow, as OBERBUERGERMEISTER: never a jitter) */
    v->drift += (v->driftv * 48.0f - v->drift) * (1.0f / (1.2f * sr));
    float wander = var * clampf(v->drift, -1.5f, 1.5f) * 0.03f;
    /* the pitches (semitones) */
    float bend = u->bendv * (float)BENDST[(int)pc[MP_BEND_PITCH]] + (u->mpe && v->ch >= 2 ? v->mbend * 48.0f : 0.0f);   /* (MPE: the note's own) */
    float base = v->pitch + v->uoff + 12.0f * ((float)(int)u->p[P_OCTAVE] - 2.0f) + uc_transpose(u->p[P_TRANSPOSE]) + bend;
    float vib = l2 * p[MP_L2_PITCH] * p[MP_L2_PITCH] * p[MP_L2_PITCH] * 12.0f;
    int tg = (int)pc[MP_OSC_TGT], to1 = tg != TG_2, to2 = tg != TG_1;
    int pmsrc = (int)pc[MP_PM_SRC];
    float pm = 0.0f;
    if (pmsrc == PM_ENV1) pm = uc_bip2(p[MP_PITCHMOD]) * 24.0f * e1o * e1depth;
    else if (pmsrc == PM_LFO1) pm = uc_bip2(p[MP_PITCHMOD]) * 12.0f * v->lval[0];
    float n1 = base + uc_tune(p[MP_O1_TUNE]) + uc_fine(p[MP_O1_FINE]) / 100.0f + (to1 ? pm : 0.0f) + vib + var * v->var[0] * 0.12f + wander;
    wsel_t w2 = wsel2((int)pc[MP_O2_WAVE]);
    float n2 = (w2.drone ? 36.0f : base) + uc_tune(p[MP_O2_TUNE]) + uc_fine(p[MP_O2_FINE]) / 100.0f + (to2 ? pm : 0.0f) + vib
               + var * v->var[1] * 0.12f - wander;
    vparams_t q;
    q.bin = bin;
    float width = bin ? 0.045f : 0.0f;                        /* (the binaural sides a few cents apart) */
    for (int sd = 0; sd < 2; sd++) {
        float off = sd ? width : -width;
        q.dt1[sd] = clampf(440.0f * fexp2((n1 + off - 69.0f) / 12.0f) / u->osr, 0.0f, 0.45f);
        q.dt2[sd] = clampf(440.0f * fexp2((n2 - off - 69.0f) / 12.0f) / u->osr, 0.0f, 0.45f);
        q.lv1[sd] = wt_level(q.dt1[sd]); q.lv2[sd] = wt_level(q.dt2[sd]);
    }
    q.w1 = wsel1((int)pc[MP_O1_WAVE]); q.w2 = w2;
    /* WAVE/PWM: by hand, or ENV 1 or LFO 1 moving it */
    int wm = (int)pc[MP_WM_SRC];
    float sh = wm == WM_MAN ? p[MP_WAVEPWM] : wm == WM_ENV1 ? p[MP_WAVEPWM] * fabsf(e1o) * e1depth : p[MP_WAVEPWM] * (0.5f + 0.5f * v->lval[0]);
    q.shape1 = clampf((to1 ? sh : 0.0f) + dst[DST_O1WAVE], 0, 1);
    q.shape2 = clampf(to2 ? sh : 0.0f, 0, 1);
    q.det1 = to1 ? p[MP_DETUNE] : 0.0f;
    q.det2 = to2 ? p[MP_DETUNE] : 0.0f;
    q.sync = (int)pc[MP_SYNC];
    /* CROSS: 1: OSC 2 modulates OSC 1; BOTH: each the other; 2: OSC 1 modulates OSC 2 */
    float xm = pmsrc == PM_CROSS ? uc_bip2(p[MP_PITCHMOD]) : 0.0f;
    xm = fabsf(xm) * 1.4f + dst[DST_XMOD];
    q.x12 = tg != TG_2 ? xm : 0.0f;
    q.x21 = tg != TG_1 ? (pmsrc == PM_CROSS ? fabsf(uc_bip2(p[MP_PITCHMOD])) * 1.4f : 0.0f) : 0.0f;
    if (tg == TG_1) q.x21 = 0.0f;
    /* LFO 1 at audio rate into an oscillator's channel */
    q.hfto = hfmode && lmode != LM_FREE ? lmode : 0;
    q.hfdt = clampf(rate / u->osr, 0, 0.45f);
    /* the mixer: 5 is unity; past the middle O.DRIVE */
    q.g1 = fmaxf(0, p[MP_MX_O1] * 2.0f + dst[DST_O1MIX] * 2.0f);
    q.g2 = fmaxf(0, p[MP_MX_O2] * 2.0f + dst[DST_O2MIX] * 2.0f);
    q.gx = p[MP_MX_EXT] * 2.0f;
    /* the VCF: CUTOFF, KEYTRACK, the MODULATION (ENV 1, LFO 1 or OSC 2), the bender, LFO 2, the matrix, CC 74 */
    int fsrc = (int)pc[MP_F_SRC];
    float velf = 1.0f - pc[MP_VEL_FENV] * (1.0f - v->vel);
    float kt = (int)pc[MP_KTRK] == KT_FULL ? 1.0f : (int)pc[MP_KTRK] == KT_HALF ? 0.5f : 0.0f;
    float envamt = (fsrc == FS_ENV1 ? uc_bip2(p[MP_F_ENV]) * 8.0f + swtd_reach_more(&ENV_REACH, p[MP_F_ENV]) : 0.0f) + dst[DST_E1CUT] * 6.0f;
    float oct = log2f(uc_cutoff(p[MP_CUTOFF])) + envamt * e1o * velf * e1depth
                + (fsrc == FS_LFO1 ? uc_bip2(p[MP_F_LFO]) * 4.0f * v->lval[0] : 0.0f)
                + kt * (v->pitch + v->uoff - 60.0f) / 12.0f + u->bendv * uc_bip(p[MP_BEND_VCF]) * 3.0f
                + l2 * p[MP_L2_VCF] * p[MP_L2_VCF] * 4.0f + dst[DST_CUTOFF] * 5.0f + (u->mpe && v->ch >= 2 ? v->mslide : u->cc74 - 0.5f) * 6.0f
                + var * v->var[2] * 0.3f;
    float delta = uc_delta(p[MP_DELTA]) + dst[DST_DELTA] * 3.0f;
    q.cutA = fexp2(oct + 0.5f * delta);
    q.cutB = fexp2(oct - 0.5f * delta);
    q.fm = fsrc == FS_OSC2 ? uc_bip2(p[MP_F_OSC2]) : 0.0f;
    float res = clampf(p[MP_RES] + dst[DST_RES] * 0.5f, 0, 1);
    q.type2 = (int)pc[MP_RESTYPE] == RES_2;
    q.k = res * res * (2.0f - res) * 1.07f;
    q.route = (int)pc[MP_ROUTE];
    if (q.route == RT_STEREO) q.ptA = q.ptB = ST_TYPE[(int)pc[MP_FT_ST]];
    else if (q.route == RT_PARALLEL) q.ptA = q.ptB = PA_TYPE[(int)pc[MP_FT_PAR]];
    else { q.ptA = SE_TYPE[(int)pc[MP_FT_SER]][0]; q.ptB = SE_TYPE[(int)pc[MP_FT_SER]][1]; }
    /* EXT: ULIS 1 hears the audio input; ULIS 2, in CASCADE, ULIS 1's voice of the same number */
    float xl = 0.0f, xr = 0.0f;
    if (m == 0) { xl = in_l; xr = in_r; }
    else if (cascade(u)) { voice_t *s1 = &u->part[0].v[v - u->part[1].v]; xl = s1->out_l * 2.2f; xr = s1->out_r * 2.2f; }
    float l, r;
    voice_tick(u, v, &q, xl, xr, &l, &r);
    if (!isfinite(l) || !isfinite(r)) {                        /* (a voice that ran away: silenced and reset) */
        memset(v->core, 0, sizeof v->core); memset(v->hb, 0, sizeof v->hb);
        v->o1c[0] = v->o1c[1] = v->o2c[0] = v->o2c[1] = 0.0f;
        l = r = 0.0f;
    }
    /* the VCA: ENV 2, ENV 3 or held open, with velocity, LFO 2 (tremolo) and the matrix */
    float vca = vsrc == VS_ENV2 ? v->e2.lvl : vsrc == VS_ENV3 ? e3o : 1.0f;
    vca = vca * (0.25f + 0.75f * vca);                     /* (the VCA's slightly exponential response: a punchier tail) */
    vca *= 1.0f - pc[MP_VEL_VCA] * (1.0f - v->vel);
    vca *= 1.0f - p[MP_L2_VCA] * gesture * 0.5f * (1.0f - l2 / fmaxf(gesture, 1e-4f));
    vca = fmaxf(0.0f, vca * (1.0f + dst[DST_VCA]));
    l *= vca; r *= vca;
    /* VOICE PAN: without BINAURAL, the voices alternately to the left and the right */
    float pan = bin ? 0.0f : v->upan * p[MP_V_PAN];
    float gl = fminf(1.0f, 1.0f - pan), gr = fminf(1.0f, 1.0f + pan);
    v->out_l = l * gl; v->out_r = r * gr;
    *L = v->out_l; *R = v->out_r;
}

/* ------------------------------------------------------------------------- render --- */
static float lfo2_tick(ud_t *u, part_t *P, int m, float bpm)
{
    const float *p = u->ps + PP(m, 0), *pc = u->p + PP(m, 0);
    int trig = (int)pc[MP_L2_TRIG];
    float gesture = trig == L2T_MW ? u->mw : fmaxf(u->mw, u->at);
    float rate = pc[MP_L2_SYNC] > 0.5f ? bpm / 60.0f / DIVQ[NDV - 1 - (int)lroundf(p[MP_L2_RATE] * (float)(NDV - 1))] : uc_lfo2(p[MP_L2_RATE]);
    rate *= 1.0f + 3.0f * p[MP_L2_RATEMOD] * gesture;
    P->l2ph += rate / u->sr;
    int wr = 0;
    if (P->l2ph >= 1.0f) { P->l2ph -= 1.0f; wr = 1; }
    float ph = P->l2ph, l2;
    switch ((int)pc[MP_L2_WAVE]) {
    case L2W_TRI: l2 = 1.0f - 4.0f * fabsf(ph - 0.5f); break;
    case L2W_SAW: l2 = 1.0f - 2.0f * ph; break;
    case L2W_SH: if (wr) P->l2sh = rndf(&u->seed); l2 = P->l2sh; break;
    case L2W_SQUARE: l2 = ph < 0.5f ? 1.0f : -1.0f; break;
    case L2W_RAMP: l2 = 2.0f * ph - 1.0f; break;
    default: P->l2sh += (rndf(&u->seed) - P->l2sh) * 0.05f; l2 = clampf(P->l2sh * 3.0f, -1, 1); break;
    }
    P->l2raw += (l2 - P->l2raw) * 0.03f;                       /* (its corners a little rounded) */
    P->l2val = P->l2raw;
    return P->l2raw;
}

void ud_render(ud_t *u, const float *in_l, const float *in_r, float *outl, float *outr, int n)
{
    u->keyclock += (unsigned)n;
    float sr = u->sr;
    if (u->out_sr != sr) { swtd_out_init(&u->out, sr); u->out_sr = sr; }
    float bpm = u->host_bpm > 0.0f ? u->host_bpm : uc_tempo(u->p[P_TEMPO]);
    /* silence: no voice, no key, no arp, nothing at the input, the effects long gone - the output is silent */
    int busy = arp_on(u, 0) || arp_on(u, 1);
    for (int m = 0; m < 2 && !busy; m++) {
        if (u->part[m].nheld) busy = 1;
        for (int k = 0; k < NV && !busy; k++) if (u->part[m].v[k].active) busy = 1;
    }
    for (int i = 0; i < n && !busy; i++)
        if ((in_l && fabsf(in_l[i]) > 1e-9f) || (in_r && fabsf(in_r[i]) > 1e-9f)) busy = 1;
    if (!busy && u->ps_still && u->quiet_n >= (long)(0.5f * sr)) {
        for (int i = 0; i < n; i++) outl[i] = outr[i] = 0.0f;
        u->ppq += (double)bpm / 60.0 / (double)sr * n;
        u->efol = 0.0f;
        return;
    }
    float out_pk = 0.0f;
    /* the shared effects' settings (once a block) */
    fx_params_t *fp = &u->fxp;
    fp->rv_on = 1; fp->rv_type = 0; fp->rv_pitch = 0;
    fp->rv_size = 0.2f + 0.8f * u->p[P_RV_SIZE];
    fp->rv_decay = 0.15f + 0.78f * u->p[P_RV_SIZE];
    fp->rv_pre = u->p[P_RV_PRE] * 0.8f;
    fp->rv_mod = 0.4f; fp->rv_rate = 0.3f;
    fp->rv_locut = u->p[P_RV_LOWCUT]; fp->rv_hicut = 1.0f - u->p[P_RV_DAMP]; fp->rv_pmix = 0; fp->rv_swell = 0; fp->rv_mix = 1;
    fp->rv_width = u->p[P_RV_WIDTH] * 1.3f; fp->rv_level = 0.9f;
    float dlm = 0.0f;                                          /* (the matrix's DELAY TIME: the newest voice's) */
    { int age = -1; for (int m = 0; m < 2; m++) for (int i = 0; i < NV; i++) { const voice_t *v = &u->part[m].v[i]; if (v->active && v->age > age) { age = v->age; dlm = v->dlmod; } } }
    if (!(dlm == dlm)) dlm = 0.0f;
    fp->dl_seconds = DIVQ[(int)u->p[P_DL_DIV]] * 60.0f / bpm * fexp2(clampf(dlm, -3.0f, 3.0f));
    fp->dl_fb = u->p[P_DL_FB] * 0.97f; fp->dl_tone = 1.0f - u->p[P_DL_DAMP]; fp->dl_level = 1.0f;
    fp->dl_ping = (int)u->p[P_DL_MODE] == DLM_PING; fp->dl_to_rv = 0.0f;
    float bal = u->p[P_FX_BAL];
    float gdl = cosf(bal * PI_F * 0.5f) * 1.2f, grv = sinf(bal * PI_F * 0.5f) * 1.2f;
    ins_params_t ip[2];
    for (int m = 0; m < 2; m++) {
        const float *p = u->p + PP(m, 0);
        ip[m].drive_on = p[MP_DRV_ON] > 0.5f; ip[m].drive_mode = (int)p[MP_DRV_MODE];
        ip[m].drive = p[MP_DRV_DRIVE]; ip[m].drive_tone = p[MP_DRV_TONE]; ip[m].drive_mix = p[MP_DRV_MIX];
        ip[m].chorus_on = p[MP_CH_ON] > 0.5f; ip[m].chorus_rate = p[MP_CH_RATE]; ip[m].chorus_depth = p[MP_CH_DEPTH];
        ip[m].chorus_delay = p[MP_CH_DELAY]; ip[m].chorus_mix = p[MP_CH_MIX];
        ip[m].low = uc_db15(p[MP_EQ_LOW]); ip[m].mid = uc_db15(p[MP_EQ_MID]); ip[m].midf = uc_eqf(p[MP_EQ_MIDF]);
        ip[m].midq = 0.3f * powf(20.0f, p[MP_EQ_BW]); ip[m].high = uc_db15(p[MP_EQ_HIGH]);
    }
    int casc = cascade(u);
    float efa = coef(0.05f, sr), efr = coef(0.24f, sr);
    for (int i = 0; i < n; i++) {
        if (!u->ps_still) {                    /* (once a whole pass changes nothing, nothing changes until a new value) */
            int moved = 0;
            for (int k = 0; k < UD_NPARAM; k++) {
                float o = u->ps[k];
                u->ps[k] += (u->p[k] - u->ps[k]) * u->smooth;
                moved |= u->ps[k] != o;
            }
            u->ps_still = !moved;
        }
        u->ppq += (double)bpm / 60.0 / (double)sr;
        float il = in_l ? in_l[i] : 0.0f, ir = in_r ? in_r[i] : 0.0f;
        float lev = 0.5f * (fabsf(il) + fabsf(ir));
        u->efol += (lev - u->efol) * (lev > u->efol ? efa : efr);
        arp_tick(u, 0);
        arp_tick(u, 1);
        float mixL = 0, mixR = 0, dlL = 0, dlR = 0, rvL = 0, rvR = 0;
        for (int m = 0; m < 2; m++) {
            part_t *P = &u->part[m];
            lfo2_tick(u, P, m, bpm);
            float pl = 0, pr = 0;
            for (int k = 0; k < NV; k++) {
                voice_t *v = &P->v[k];
                if (!v->active) { v->out_l = v->out_r = 0; continue; }
                float l, r;
                voice_sample(u, m, v, il, ir, bpm, &l, &r);
                pl += l; pr += r;
            }
            pl *= 0.4f; pr *= 0.4f;
            if (m == 0 && casc) continue;                   /* (ULIS 1 is heard through ULIS 2) */
            ins_tick(&P->ins, &ip[m], &pl, &pr);
            {
                const float k = 1.0f - 2.0f * PI_F * 8.0f / sr;
                float yl = pl - P->dcx[0] + k * P->dcy[0], yr = pr - P->dcx[1] + k * P->dcy[1];
                P->dcx[0] = pl; P->dcx[1] = pr; P->dcy[0] = yl; P->dcy[1] = yr;
                pl = yl; pr = yr;
            }
            const float *ps = u->ps + PP(m, 0);
            float send = ps[MP_FXSEND] * ps[MP_FXSEND];       /* (pre-fader, as on the DMNO) */
            dlL += pl * send * gdl; dlR += pr * send * gdl; rvL += pl * send * grv; rvR += pr * send * grv;
            float pan = uc_bip(ps[MP_PAN]), lv = ps[MP_LEVEL] * 1.25f;
            lv *= lv;
            float gl = lv * fminf(1.0f, 1.0f - pan), gr = lv * fminf(1.0f, 1.0f + pan);
            mixL += pl * gl; mixR += pr * gr;
            P->meter += (0.5f * (fabsf(pl * gl) + fabsf(pr * gr)) - P->meter) * 0.0005f;
        }
        float fl, fr;
        fx_tick(u->fx, fp, dlL, dlR, rvL, rvR, &fl, &fr);
        float vol = u->ps[P_VOLUME] / 0.7f;
        vol *= vol;
        float L = (mixL + fl) * vol, R = (mixR + fr) * vol;
        swtd_out_tick(&u->out, &L, &R);         /* (warmth, high guard, a limiter riding the gain: chords never distorted, never past -3 dBFS) */
        outl[i] = L; outr[i] = R;
        out_pk = fmaxf(out_pk, fmaxf(fabsf(L), fabsf(R)));
    }
    u->quiet_n = !busy && out_pk < 1e-6f ? u->quiet_n + n : 0;
}

/* -------------------------------------------------------------------------- panel --- */
int ud_voices(const ud_t *u, int part, int *notes)
{
    int nv = part_nv(u, part & 1);
    for (int i = 0; i < nv; i++) notes[i] = u->part[part & 1].v[i].active ? u->part[part & 1].v[i].note : -1;
    return nv;
}
static const voice_t *newest(const ud_t *u, int part)
{
    const voice_t *b = 0;
    for (int i = 0; i < NV; i++) { const voice_t *v = &u->part[part & 1].v[i]; if (v->active && (!b || v->age > b->age)) b = v; }
    return b;
}
float ud_env(const ud_t *u, int part, int which)
{
    const voice_t *v = newest(u, part);
    if (!v) return 0;
    return which == 0 ? v->e1.lvl : which == 1 ? v->e2.lvl : v->e3.lvl;
}
float ud_lfo(const ud_t *u, int part, int which)
{
    if (which) return u->part[part & 1].l2raw;
    const voice_t *v = newest(u, part);
    return v ? v->lval[0] : 0.0f;
}
float ud_level(const ud_t *u, int part) { return u->part[part & 1].meter; }

/* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off): the key
   counts twice, and the old note-off does not cut the new note (in the arpeggio or a voice) */
void ud_note_on(ud_t *u, int note, float vel)
{
    if (vel <= 0.0f) { ud_note_off(u, note); return; }
    if (note < 0 || note > 127) { ud_note_on_k(u, note, vel); return; }
    int k_ = (note);
    if (u->kcount[k_] > 0) u->kagain[k_] = u->keyclock;
    if (u->kcount[k_] < 255) u->kcount[k_]++;
    ud_note_on_k(u, note, vel);
}
void ud_note_off(ud_t *u, int note)
{
    if (note < 0 || note > 127) { ud_note_off_k(u, note); return; }
    int k_ = (note);
    if (u->kcount[k_] > 1 && u->keyclock - u->kagain[k_] < 1024u) { u->kcount[k_]--; return; }
    u->kcount[k_] = 0;
    ud_note_off_k(u, note);
}

/* ------------------------------------------------------------------------------------ MPE --- */
void ud_mpe(ud_t *u, int on) { u->mpe = on ? 1 : 0; }
void ud_note_on_ch(ud_t *u, int note, float vel, int ch)
{
    u->note_ch = ch >= 0 && ch <= 16 ? ch : 0;
    ud_note_on(u, note, vel);
    u->note_ch = 0;                      /* (what the arp starts later is nobody's channel) */
}
void ud_bend_ch(ud_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { ud_bend(u, x); return; }
    u->ch_bend[ch] = x < -1 ? -1 : x > 1 ? 1 : x;
    for (int k = 0; k < 2 * NV; k++) if (u->part[k / NV].v[k % NV].ch == ch) u->part[k / NV].v[k % NV].mbend = u->ch_bend[ch];
}
void ud_pressure_ch(ud_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { ud_pressure(u, x); return; }
    u->ch_press[ch] = x < 0 ? 0 : x > 1 ? 1 : x;
    for (int k = 0; k < 2 * NV; k++) if (u->part[k / NV].v[k % NV].ch == ch) u->part[k / NV].v[k % NV].mpress = u->ch_press[ch];
}
void ud_slide(ud_t *u, int ch, float x)
{
    if (!u->mpe || ch < 2 || ch > 16) return;
    u->ch_slide[ch] = (x < 0 ? 0 : x > 1 ? 1 : x) - 0.5f;
    for (int k = 0; k < 2 * NV; k++) if (u->part[k / NV].v[k % NV].ch == ch) u->part[k / NV].v[k % NV].mslide = u->ch_slide[ch];
}
