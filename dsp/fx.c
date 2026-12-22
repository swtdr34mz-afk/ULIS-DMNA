/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* ULIS-DMNA's shared effects (see fx.h). The REVERB (from KONSEQUENT 37), one sample at a time:
 *   PREDELAY -> input bandwidth -> 4 input diffusers -> the tank:
 *     PLATE      two cross-coupled branches (a modulated allpass, a line, damping, an allpass, a line), the outputs
 *                taken from seven points of the tank on each side
 *     CATHEDRAL  eight long lines through a Householder matrix, each read with its own slow modulation, damped and cut
 *   DECAY sets the loop's gain for a T60 of 0.4 s .. 40 s, at the top an endless hold (the input fades out, the tail
 *   stays); the damping (TONE) and a low cut act inside the loop, so the tail darkens and thins as it decays. */
#include "fx.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../common/swtd_delay.h"

#define PI_F 3.14159265f
#define NPRE 4
#define NFDN 8

static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float tanh_f(float x)
{
    x = clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline float sin01(float p)
{
    float x = (p < 0.5f ? p : p - 1.0f) * 2.0f;
    float y = 4.0f * x * (1.0f - fabsf(x));
    return y * (0.775f + 0.225f * fabsf(y));
}

/* a delay line with an allpass around it, read at a fractional (modulated) length */
typedef struct { float *b; int len, w; float base; } line_t;
static void line_alloc(line_t *l, float ms, float extra_ms, float sr)
{
    l->base = ms * 0.001f * sr;
    l->len = (int)(l->base + extra_ms * 0.001f * sr) + 8;
    l->b = (float *)calloc((size_t)l->len, sizeof(float));
    l->w = 0;
}
static inline float line_read(const line_t *l, float delay)
{
    if (!(delay >= 0.0f && delay < (float)l->len)) delay = delay >= (float)l->len ? (float)l->len - 2.0f : 0.0f;   /* (never outside the line) */
    float pos = (float)l->w - delay;
    while (pos < 0) pos += (float)l->len;
    int i0 = (int)pos;
    float fr = pos - (float)i0;
    if (i0 >= l->len) i0 -= l->len;
    int i1 = i0 + 1 >= l->len ? 0 : i0 + 1;
    return l->b[i0] + (l->b[i1] - l->b[i0]) * fr;
}
static inline void line_write(line_t *l, float x) { l->b[l->w] = x; if (++l->w >= l->len) l->w = 0; }
static inline float ap_tick(line_t *l, float x, float g, float delay)
{
    float d = line_read(l, delay);
    float y = -g * x + d;
    line_write(l, x + g * y);
    return y;
}

struct fx {
    float sr;
    /* the reverb */
    line_t pre[2], idiff[2][NPRE];
    line_t pa1[2], pd1[2], pa2[2], pd2[2];          /* the plate's two branches */
    line_t fdn[NFDN];
    float pdamp[2], plow[2], fdamp[NFDN], flow[NFDN], fb_plate[2];
    float bw[2], lfo, lfo2, rv_in_env, hold;
    line_t ps;                                      /* the pitch shifter's line */
    float psph, psfb, ps_lp;
    float size_s;                                   /* SIZE, smoothed */
    float out_lp[2];
    /* the DELAY */
    line_t dl[2];
    float dl_lp[2], dl_hp[2], dl_time, dl_dip;
};

static void free_lines(fx_t *f)
{
    line_t *all[] = { &f->pre[0], &f->pre[1], &f->pa1[0], &f->pa1[1], &f->pd1[0], &f->pd1[1],
                      &f->pa2[0], &f->pa2[1], &f->pd2[0], &f->pd2[1], &f->ps, &f->dl[0], &f->dl[1] };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) { free(all[i]->b); all[i]->b = 0; }
    for (int c = 0; c < 2; c++) {
        for (int i = 0; i < NPRE; i++) { free(f->idiff[c][i].b); f->idiff[c][i].b = 0; }
    }
    for (int i = 0; i < NFDN; i++) { free(f->fdn[i].b); f->fdn[i].b = 0; }
}

void fx_set_rate(fx_t *f, float sr)
{
    static const float IDIFF[2][NPRE] = { { 4.77f, 3.59f, 12.73f, 9.31f }, { 4.97f, 3.71f, 13.11f, 9.67f } };
    static const float FDN_MS[NFDN] = { 89.3f, 101.9f, 117.1f, 131.3f, 149.9f, 163.7f, 181.1f, 197.3f };
    free_lines(f);
    float keep = f->size_s;
    memset(f, 0, sizeof *f);
    f->sr = sr;
    f->size_s = keep > 0 ? keep : 0.6f;
    for (int c = 0; c < 2; c++) {
        line_alloc(&f->pre[c], 260.0f, 0, sr);
        for (int i = 0; i < NPRE; i++) line_alloc(&f->idiff[c][i], IDIFF[c][i], 0, sr);
        /* the plate's lengths at SIZE 1 (they are read shorter for a smaller SIZE) */
        line_alloc(&f->pa1[c], c ? 30.5f : 22.6f, 9.0f, sr);
        line_alloc(&f->pd1[c], c ? 141.7f : 149.6f, 0, sr);
        line_alloc(&f->pa2[c], c ? 89.2f : 60.5f, 0, sr);
        line_alloc(&f->pd2[c], c ? 106.3f : 125.0f, 0, sr);
    }
    for (int i = 0; i < NFDN; i++) line_alloc(&f->fdn[i], FDN_MS[i] * 1.6f, 14.0f, sr);
    line_alloc(&f->ps, 90.0f, 0, sr);
    line_alloc(&f->dl[0], 2600.0f, 0, sr);
    line_alloc(&f->dl[1], 2600.0f, 0, sr);
    f->dl_time = 0.3f * sr;
    f->dl_dip = 1.0f;
}

fx_t *fx_new(float sr)
{
    fx_t *f = (fx_t *)calloc(1, sizeof(fx_t));
    if (!f) return 0;
    fx_set_rate(f, sr);
    return f;
}
void fx_free(fx_t *f) { if (f) { free_lines(f); free(f); } }

void fx_clear(fx_t *f)
{
    float sr = f->sr;
    fx_set_rate(f, sr);
}

/* ------------------------------------------------------------------------ the reverb --- */
static const float PITCH_RATIO[6] = { 1.0f, 0.5f, 0.6674f, 1.4983f, 2.0f, 4.0f };   /* OFF, -OCT, -5TH, +5TH, +OCT, +2 OCT */

static void reverb_tick(fx_t *f, const fx_params_t *p, float inL, float inR, float *l, float *r, int trig)
{
    float sr = f->sr;
    f->size_s += (clampf(p->rv_size, 0.05f, 1.0f) - f->size_s) * 0.0002f;
    float size = 0.25f + 0.75f * f->size_s;
    int cath = p->rv_type == 1;
    /* DECAY: the T60 (0.4 s .. 40 s); at the top the tail holds and the input fades out */
    float t60 = 0.4f * powf(100.0f, clampf(p->rv_decay, 0, 0.98f) / 0.98f) * (cath ? 1.6f : 1.0f);
    int hold = p->rv_decay > 0.985f;
    f->hold += ((hold ? 1.0f : 0.0f) - f->hold) * 0.0005f;
    /* SWELL: each attack fades the reverb's input in again */
    if (trig) f->rv_in_env = 0.0f;
    float sw = p->rv_swell;
    float swa = sw < 0.01f ? 1.0f : 1.0f - expf(-1.0f / (0.05f * powf(80.0f, sw) * sr));
    f->rv_in_env += (1.0f - f->rv_in_env) * swa;
    float gin = f->rv_in_env * (1.0f - f->hold);
    /* PITCH: the tail shifted, fed back in */
    float ps = 0.0f;
    if (p->rv_pitch > 0 && p->rv_pitch < 6) {
        float ratio = PITCH_RATIO[p->rv_pitch], win = 0.07f * sr;
        f->psph += (1.0f - ratio) / win;
        if (f->psph >= 1.0f) f->psph -= 1.0f;
        if (f->psph < 0.0f) f->psph += 1.0f;
        float ph2 = f->psph + 0.5f; if (ph2 >= 1.0f) ph2 -= 1.0f;
        float a = line_read(&f->ps, 2.0f + f->psph * win), b = line_read(&f->ps, 2.0f + ph2 * win);
        float wa = sin01(f->psph * 0.5f) , wb = sin01(ph2 * 0.5f);       /* (a sine window each: their sum is level) */
        ps = (a * wa + b * wb);
        f->ps_lp += (ps - f->ps_lp) * 0.35f;                             /* (the shifted copy a little darker) */
        ps = f->ps_lp * p->rv_pmix * 0.55f;
    }
    /* PREDELAY, the input's bandwidth, the diffusers */
    float pre = 1.0f + clampf(p->rv_pre, 0, 1) * 0.25f * sr;
    float in[2] = { inL * gin + ps, inR * gin + ps };
    float bwa = 1.0f - expf(-2.0f * PI_F * 9000.0f / sr);
    for (int c = 0; c < 2; c++) {
        line_write(&f->pre[c], in[c] + 1e-20f);
        float x = line_read(&f->pre[c], pre);
        f->bw[c] += (x - f->bw[c]) * bwa;
        x = f->bw[c];
        static const float G[NPRE] = { 0.75f, 0.75f, 0.625f, 0.625f };
        for (int k = 0; k < NPRE; k++) x = ap_tick(&f->idiff[c][k], x, G[k], f->idiff[c][k].base * (0.6f + 0.4f * size));
        in[c] = x;
    }
    /* the loop's filters: HI CUT (damping) and LO CUT */
    float hic = 1200.0f * powf(15.0f, p->rv_hicut), loc = 20.0f * powf(40.0f, p->rv_locut);
    float da = 1.0f - expf(-2.0f * PI_F * clampf(hic, 200.0f, 0.45f * sr) / sr);
    float la = 1.0f - expf(-2.0f * PI_F * loc / sr);
    /* MODULATE: two slow LFOs, their speed from MOD SPEED */
    float rate = 0.08f * powf(60.0f, p->rv_rate);
    f->lfo += rate / sr; if (f->lfo >= 1.0f) f->lfo -= 1.0f;
    f->lfo2 += rate * 0.618f / sr; if (f->lfo2 >= 1.0f) f->lfo2 -= 1.0f;
    float m1 = sin01(f->lfo), m2 = sin01(f->lfo2);
    float depth = p->rv_mod * 0.0035f * sr;
    float outL, outR;
    if (!cath) {
        /* PLATE: each branch takes the input and the other branch's end */
        float y[2];
        for (int c = 0; c < 2; c++) {
            float len1 = f->pd1[c].base * size, len2 = f->pd2[c].base * size;
            float loop = (f->pa1[c].base + len1 + f->pa2[c].base + len2) / sr;
            float g = hold ? 1.0f : powf(10.0f, -3.0f * loop / t60);
            g = g * (1.0f - f->hold) + f->hold * 0.9999f;
            float x = in[c] + f->fb_plate[1 - c];
            float mod = (c ? m2 : m1) * depth;
            x = ap_tick(&f->pa1[c], x, -0.7f, f->pa1[c].base + depth + mod);
            line_write(&f->pd1[c], x);
            x = line_read(&f->pd1[c], len1);
            f->pdamp[c] += (x - f->pdamp[c]) * da; x = f->pdamp[c];
            f->plow[c] += (x - f->plow[c]) * la; x -= f->plow[c];
            x *= g;
            x = ap_tick(&f->pa2[c], x, 0.5f, f->pa2[c].base);
            line_write(&f->pd2[c], x);
            x = line_read(&f->pd2[c], len2) * g;
            f->fb_plate[c] = tanh_f(x * 0.9f) / 0.9f;   /* (a soft ceiling: an endless hold never runs away) */
            y[c] = x;
        }
        (void)y;
        /* the outputs: seven points of the tank a side, the sides from opposite places */
        float s1 = size;
        outL = 0.6f * (line_read(&f->pd1[1], f->pd1[1].base * s1 * 0.09f) + line_read(&f->pd1[1], f->pd1[1].base * s1 * 0.67f)
                       - line_read(&f->pa2[1], f->pa2[1].base * 0.43f) + line_read(&f->pd2[1], f->pd2[1].base * s1 * 0.6f)
                       - line_read(&f->pd1[0], f->pd1[0].base * s1 * 0.45f) - line_read(&f->pa2[0], f->pa2[0].base * 0.21f)
                       - line_read(&f->pd2[0], f->pd2[0].base * s1 * 0.24f));
        outR = 0.6f * (line_read(&f->pd1[0], f->pd1[0].base * s1 * 0.12f) + line_read(&f->pd1[0], f->pd1[0].base * s1 * 0.73f)
                       - line_read(&f->pa2[0], f->pa2[0].base * 0.39f) + line_read(&f->pd2[0], f->pd2[0].base * s1 * 0.53f)
                       - line_read(&f->pd1[1], f->pd1[1].base * s1 * 0.41f) - line_read(&f->pa2[1], f->pa2[1].base * 0.27f)
                       - line_read(&f->pd2[1], f->pd2[1].base * s1 * 0.31f));
    } else {
        /* CATHEDRAL: eight lines through a Householder matrix */
        float v[NFDN], sum = 0.0f;
        for (int i = 0; i < NFDN; i++) {
            float len = f->fdn[i].base * (0.45f + 0.55f * size);
            float mod = (i & 1 ? m2 : m1) * depth * (0.6f + 0.1f * (float)i) * ((i & 2) ? -1.0f : 1.0f);
            float x = line_read(&f->fdn[i], len + depth * 1.5f + mod);
            f->fdamp[i] += (x - f->fdamp[i]) * da; x = f->fdamp[i];
            f->flow[i] += (x - f->flow[i]) * la; x -= f->flow[i];
            float g = hold ? 1.0f : powf(10.0f, -3.0f * (len / sr) / t60);
            g = g * (1.0f - f->hold) + f->hold * 0.9999f;
            v[i] = x * g;
            sum += v[i];
        }
        sum *= 2.0f / (float)NFDN;
        outL = outR = 0.0f;
        for (int i = 0; i < NFDN; i++) {
            float x = v[i] - sum + (i & 1 ? in[1] : in[0]) * (i & 2 ? -0.5f : 0.5f);
            line_write(&f->fdn[i], tanh_f(x * 0.8f) / 0.8f);
            if (i & 1) outR += (i & 2 ? -v[i] : v[i]); else outL += (i & 2 ? -v[i] : v[i]);
        }
        outL *= 0.45f; outR *= 0.45f;
    }
    line_write(&f->ps, 0.5f * (outL + outR) + 1e-20f);
    *l = outL;
    *r = outR;
}

/* ------------------------------------------------------------------------ the delay --- */
/* stereo or PING-PONG; the time glides to a new value (a tape's pitch bend, no clicks); TONE darkens the repeats,
 * the lows are kept out of them; the feedback saturates softly (a high FEEDBACK swells, never explodes) */
static void delay_tick(fx_t *f, const fx_params_t *p, float inL, float inR, float *l, float *r)
{
    float sr = f->sr;
    float secs = p->dl_seconds;
    if (!(secs == secs)) secs = 0.3f;
    float target = clampf(secs, 0.005f, 2.5f) * sr;
    if (!(f->dl_time == f->dl_time)) f->dl_time = target;
    const float dgain = swtd_dl_move(&f->dl_time, &f->dl_dip, target, 1.0f - expf(-1.0f / (0.12f * sr)), 1.0f, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
    float a = dgain * line_read(&f->dl[0], f->dl_time), b = dgain * line_read(&f->dl[1], f->dl_time);
    float fbk = clampf(p->dl_fb, 0.0f, 1.0f) * 1.02f;
    float lpa = 1.0f - expf(-2.0f * PI_F * (800.0f * powf(20.0f, p->dl_tone)) / sr);
    float hpa = 1.0f - expf(-2.0f * PI_F * 90.0f / sr);
    float w[2] = { a, b };
    for (int c = 0; c < 2; c++) {
        f->dl_lp[c] += (w[c] - f->dl_lp[c]) * lpa;
        f->dl_hp[c] += (f->dl_lp[c] - f->dl_hp[c]) * hpa;
        w[c] = f->dl_lp[c] - f->dl_hp[c];
    }
    if (p->dl_ping) {
        line_write(&f->dl[0], 0.5f * (inL + inR) + tanh_f(w[1] * fbk));
        line_write(&f->dl[1], tanh_f(w[0] * fbk));
    } else {
        line_write(&f->dl[0], inL + tanh_f(w[0] * fbk));
        line_write(&f->dl[1], inR + tanh_f(w[1] * fbk));
    }
    if (p->dl_ping) {   /* (the second side's echoes come a feedback quieter by nature: evened out, so the repeats sit as loud left as right) */
        float fb = fbk > 1.0f ? 1.0f : fbk, g = fb > 0.35f ? fb : 0.35f;
        float p1 = sqrtf((1.0f + fb * fb) / (1.0f + fb * fb / (g * g)));
        a *= p1; b *= p1 / g;
    }
    *l = a; *r = b;
}

void fx_tick(fx_t *f, const fx_params_t *p, float dl_l, float dl_r, float rv_l, float rv_r, float *l, float *r)
{
    float a = 0, b = 0, c = 0, d = 0;
    delay_tick(f, p, dl_l, dl_r, &a, &b);
    reverb_tick(f, p, rv_l + (a * p->dl_to_rv), rv_r + (b * p->dl_to_rv), &c, &d, 0);
    /* WIDTH: the reverb's sides */
    float m = 0.5f * (c + d), s = 0.5f * (c - d) * p->rv_width;
    *l = a * p->dl_level + (m + s) * p->rv_level;
    *r = b * p->dl_level + (m - s) * p->rv_level;
}

/* ---------------------------------------------------------------- a part's insert chain --- */
void ins_reset(ins_t *s, float sr)
{
    memset(s, 0, sizeof *s);
    s->sr = sr;
    s->chlen = (int)(0.04f * sr) + 8;
    if (s->chlen > INS_CHMAX) s->chlen = INS_CHMAX;
    for (int i = 0; i < 3; i++) { s->eq[i].b0 = 1; }
    s->last_low = s->last_mid = s->last_midf = s->last_high = s->last_high2 = -99.0f;
}

static void biquad_set(biquad_t *q, int kind, float f, float db, float qq, float sr)
{
    float A = powf(10.0f, db / 40.0f), w = 2.0f * PI_F * f / sr, cs = cosf(w), sn = sinf(w);
    float b0, b1, b2, a0, a1, a2;
    if (kind == 1) {                                   /* peaking */
        float al = sn / (2.0f * qq);
        b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A;
    } else {                                           /* shelves (S = 1) */
        float al = sn / 2.0f * sqrtf(2.0f), sa = 2.0f * sqrtf(A) * al;
        if (kind == 0) {   /* low */
            b0 = A * ((A + 1) - (A - 1) * cs + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sa);
            a0 = (A + 1) + (A - 1) * cs + sa; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sa;
        } else {           /* high */
            b0 = A * ((A + 1) + (A - 1) * cs + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sa);
            a0 = (A + 1) - (A - 1) * cs + sa; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sa;
        }
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0;
}
static inline float biquad(biquad_t *q, int c, float x)
{
    float y = q->b0 * x + q->z1[c];
    q->z1[c] = q->b1 * x - q->a1 * y + q->z2[c];
    q->z2[c] = q->b2 * x - q->a2 * y;
    return y;
}

void ins_tick(ins_t *s, const ins_params_t *p, float *l, float *r)
{
    float sr = s->sr, L = *l, R = *r;
    /* the DRIVER (digital, as on the DMNO: harder-edged than the mixer's analog O.DRIVE) */
    if (p->drive_on) {
        float g = 1.0f + 24.0f * p->drive * p->drive;
        float x[2] = { L, R };
        float ta = 1.0f - expf(-2.0f * PI_F * (600.0f * powf(25.0f, p->drive_tone)) / sr);
        for (int c = 0; c < 2; c++) {
            float in = x[c] * g, y;
            if (p->drive_mode == 0) y = tanh_f(in + 0.15f) - tanh_f(0.15f);                 /* TUBE: soft, a little even */
            else if (p->drive_mode == 1) y = clampf(in, -1.0f, 1.0f) * 0.9f + 0.1f * tanh_f(in); /* CLIP */
            else { float q = tanh_f(in * 2.0f); y = q * fabsf(q) * 1.1f + 0.2f * tanh_f(in * 8.0f) * (q > 0 ? 1.0f : 0.6f); } /* FUZZ */
            s->dlp[c] += (y - s->dlp[c]) * ta;
            y = s->dlp[c] * (0.75f / (0.6f + 0.4f * fminf(1.0f, g / 4.0f)));
            x[c] = x[c] + (y - x[c]) * p->drive_mix;
        }
        L = x[0]; R = x[1];
    }
    /* the CHORUS: two modulated BBD-like lines, the left and right copies in opposite phase, a slow second LFO
       detuning the first a little (no two sweeps alike) */
    if (p->chorus_on) {
        float rate = 0.08f * powf(60.0f, p->chorus_rate);
        s->chph += rate / sr; if (s->chph >= 1.0f) s->chph -= 1.0f;
        s->chph2 += rate * 0.137f / sr; if (s->chph2 >= 1.0f) s->chph2 -= 1.0f;
        float tri = 4.0f * fabsf(s->chph - 0.5f) - 1.0f, w = sin01(s->chph2) * 0.25f;
        float base = (0.0015f + 0.018f * p->chorus_delay) * sr, depth = (0.0004f + 0.0045f * p->chorus_depth) * sr;
        float in = 0.5f * (L + R);
        s->chbuf[s->chw] = in;
        float dd[2] = { base + depth * (1.0f + tri + w), base + depth * (1.0f - tri - w) };
        float out[2];
        for (int c = 0; c < 2; c++) {
            float pos = (float)s->chw - dd[c];
            while (pos < 0) pos += (float)s->chlen;
            int i0 = (int)pos; float fr = pos - (float)i0;
            if (i0 >= s->chlen) i0 -= s->chlen;
            int i1 = i0 + 1 >= s->chlen ? 0 : i0 + 1;
            float v = s->chbuf[i0] + (s->chbuf[i1] - s->chbuf[i0]) * fr;
            s->chlp[c] += (v - s->chlp[c]) * 0.45f;   /* (a BBD's darker copy) */
            out[c] = s->chlp[c];
        }
        if (++s->chw >= s->chlen) s->chw = 0;
        float m = p->chorus_mix;
        L = L * (1.0f - 0.45f * m) + out[0] * m;
        R = R * (1.0f - 0.45f * m) + out[1] * m;
    }
    /* the EQ */
    if (p->low != s->last_low) { biquad_set(&s->eq[0], 0, 110.0f, p->low, 0.7f, sr); s->last_low = p->low; }
    if (p->mid != s->last_mid || p->midf != s->last_midf || p->midq != s->last_high2) {
        biquad_set(&s->eq[1], 1, p->midf, p->mid, p->midq, sr); s->last_mid = p->mid; s->last_midf = p->midf; s->last_high2 = p->midq;
    }
    if (p->high != s->last_high) { biquad_set(&s->eq[2], 2, 7000.0f, p->high, 0.7f, sr); s->last_high = p->high; }
    if (fabsf(p->low) > 0.05f) { L = biquad(&s->eq[0], 0, L); R = biquad(&s->eq[0], 1, R); }
    if (fabsf(p->mid) > 0.05f) { L = biquad(&s->eq[1], 0, L); R = biquad(&s->eq[1], 1, R); }
    if (fabsf(p->high) > 0.05f) { L = biquad(&s->eq[2], 0, L); R = biquad(&s->eq[2], 1, R); }
    *l = L; *r = R;
}
