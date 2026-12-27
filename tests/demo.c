/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The engine's tests: every factory performance played (a chord, a phrase, a held note), checked for silence, clipping,
 * NaNs and its CPU; the filter's self-oscillation follows the cutoff; the resonance types keep or lose the lows; the
 * play modes send the notes where they belong. Each sound written as a WAV (tests/out) to listen to.
 *   cc -O2 -o demo demo.c ../dsp/ulis.c ../dsp/params.c ../dsp/params_data.c ../dsp/presets.c ../dsp/fx.c -lm  */
#include "../dsp/ulis.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SR 48000
static int fails = 0;
static void check(int ok, const char *what) { printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    unsigned char h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                            0x80, 0xbb, 0, 0, 0, 0xee, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0 };
    int riff = 36 + bytes;
    memcpy(h + 4, &riff, 4); memcpy(h + 40, &bytes, 4);
    fwrite(h, 1, 44, f);
    for (int i = 0; i < n; i++) {
        short s[2] = { (short)lrintf(fmaxf(-1, fminf(1, l[i])) * 32767.0f), (short)lrintf(fmaxf(-1, fminf(1, r[i])) * 32767.0f) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

static ud_t *with_preset(int i)
{
    ud_t *u = ud_new(SR);
    float v[UD_NPARAM];
    ud_legacy_values(i, v);
    for (int p = 0; p < UD_NPARAM; p++) ud_param(u, p, v[p]);
    ud_set_rate(u, SR);
    return u;
}

/* a phrase: a chord, then single notes, then a held low note; 6 s */
static void play(ud_t *u, float *l, float *r, int n)
{
    static const int CH[4] = { 57, 60, 64, 67 }, LINE[8] = { 45, 52, 57, 60, 64, 60, 57, 52 };
    int blk = 128;
    for (int i = 0; i < n; i += blk) {
        int t = i;
        if (t == 0) for (int k = 0; k < 4; k++) ud_note_on(u, CH[k], 0.85f);
        if (t == SR * 3 / 2) for (int k = 0; k < 4; k++) ud_note_off(u, CH[k]);
        for (int k = 0; k < 8; k++) {
            int on = SR * 2 + k * SR / 4;
            if (t == on) ud_note_on(u, LINE[k], 0.6f + 0.05f * (float)k);
            if (t == on + SR / 6) ud_note_off(u, LINE[k]);
        }
        if (t == SR * 4) ud_note_on(u, 40, 0.9f);
        if (t == SR * 5) ud_note_off(u, 40);
        ud_render(u, 0, 0, l + i, r + i, i + blk <= n ? blk : n - i);
    }
}

/* all the voices that sound, both parts */
static int ud_sounding(const ud_t *u)
{
    int notes[UD_VOICES], n = 0;
    for (int l = 0; l < 2; l++)
        for (int k = 0, a = ud_voices(u, l, notes); k < a; k++)
            n += notes[k] >= 0;
    return n;
}

int main(void)
{
    check(UD_NPRESETS == 4, "factory: INIT + 3 SIGNATURE");
    const int n = SR * 6;
    float *l = malloc(sizeof(float) * n), *r = malloc(sizeof(float) * n);
    char path[256];
    printf("HERRIN: %d factory performances, %d parameters\n", UD_NLEGACY, UD_NPARAM);
    double worst = 0;
    for (int i = 0; i < UD_NLEGACY; i++) {
        ud_t *u = with_preset(i);
        clock_t t0 = clock();
        play(u, l, r, n);
        double cpu = (double)(clock() - t0) / CLOCKS_PER_SEC / 6.0 * 100.0;
        if (cpu > worst) worst = cpu;
        double s = 0, pk = 0; int bad = 0;
        for (int k = 0; k < n; k++) {
            if (!isfinite(l[k]) || !isfinite(r[k])) bad++;
            s += l[k] * l[k] + r[k] * r[k];
            if (fabs(l[k]) > pk) pk = fabs(l[k]);
            if (fabs(r[k]) > pk) pk = fabs(r[k]);
        }
        double rms = sqrt(s / (2.0 * n));
        char what[160];
        snprintf(what, sizeof what, "%-20s rms %.3f peak %.2f cpu %4.1f%%", UD_LEGACY[i].name, rms, pk, cpu);
        check(bad == 0 && rms > 0.008 && rms < 0.5, what);
        snprintf(path, sizeof path, "out/%02d %s.wav", i + 1, UD_LEGACY[i].name);
        wav(path, l, r, n);
        ud_free(u);
    }
    printf("  (the heaviest: %.1f%% of one core)\n", worst);

    /* the filter: self-oscillation at the cutoff, in both resonance types */
    for (int t = 0; t < 2; t++)
        for (float c = 0.4f; c < 0.75f; c += 0.15f) {
            ud_t *u = ud_new(SR);
            ud_param(u, P1(MP_MX_O1), 0); ud_param(u, P1(MP_RES), 1); ud_param(u, P1(MP_RESTYPE), (float)t);
            ud_param(u, P1(MP_CUTOFF), c); ud_param(u, P1(MP_KTRK), KT_OFF);
            ud_note_on(u, 60, 1);
            ud_render(u, 0, 0, l, r, SR);
            int zc = 0;
            for (int k = SR / 2; k < SR - 1; k++) if (l[k] <= 0 && l[k + 1] > 0) zc++;
            float want = 20.0f * powf(1000.0f, c), got = (float)zc * 2.0f;
            char what[120];
            snprintf(what, sizeof what, "resonance type %d self-oscillates at the cutoff: %.0f Hz (cutoff %.0f Hz)", t + 1, got, want);
            check(fabsf(got / want - 1.0f) < 0.12f, what);
            ud_free(u);
        }
    /* the resonance types: type 1 keeps the lows, type 2 loses them */
    {
        float lv[2];
        for (int t = 0; t < 2; t++) {
            ud_t *u = ud_new(SR);
            ud_param(u, P1(MP_O1_WAVE), W_SINE); ud_param(u, P1(MP_RES), 0.8f); ud_param(u, P1(MP_RESTYPE), (float)t);
            ud_param(u, P1(MP_CUTOFF), 0.5f); ud_param(u, P1(MP_KTRK), KT_OFF);
            ud_note_on(u, 33, 1);
            ud_render(u, 0, 0, l, r, SR);
            double s = 0; for (int k = SR / 2; k < SR; k++) s += l[k] * l[k];
            lv[t] = (float)sqrt(s / (SR / 2));
            ud_free(u);
        }
        check(lv[0] > lv[1] * 1.8f, "resonance type 1 keeps the lows that type 2 loses");
    }
    /* the play modes */
    {
        int notes[4];
        ud_t *u = ud_new(SR);
        ud_param(u, P_PLAYMODE, PLM_SPLIT); ud_param(u, P_SPLIT, 0.5f);       /* C4 */
        ud_note_on(u, 48, 1); ud_note_on(u, 72, 1);
        ud_render(u, 0, 0, l, r, 256);
        int a = ud_voices(u, 0, notes), in1 = 0, in2 = 0;
        for (int k = 0; k < a; k++) if (notes[k] == 72) in1 = 1;
        a = ud_voices(u, 1, notes);
        for (int k = 0; k < a; k++) if (notes[k] == 48) in2 = 1;
        check(in1 && in2, "SPLIT: the upper key to ULIS 1, the lower one to ULIS 2");
        ud_free(u);
        u = ud_new(SR);
        ud_param(u, P_PLAYMODE, PLM_ONETWO);
        ud_note_on(u, 40, 1); ud_note_on(u, 64, 1); ud_note_on(u, 67, 1);
        ud_render(u, 0, 0, l, r, 256);
        a = ud_voices(u, 0, notes); int c1 = 0, c2 = 0;
        for (int k = 0; k < a; k++) if (notes[k] >= 0) c1++;
        a = ud_voices(u, 1, notes);
        for (int k = 0; k < a; k++) if (notes[k] >= 0) c2++;
        check(c1 == 1 && c2 == 2, "ONE-TWO: the first key ULIS 1, the following ones ULIS 2");
        ud_free(u);
        u = ud_new(SR);
        ud_param(u, P_PLAYMODE, PLM_CASCADE); ud_param(u, P2(MP_MX_EXT), 0.6f); ud_param(u, P2(MP_MX_O1), 0);
        ud_note_on(u, 60, 1);
        ud_render(u, 0, 0, l, r, SR / 2);
        double s = 0; for (int k = SR / 4; k < SR / 2; k++) s += l[k] * l[k];
        check(sqrt(s / (SR / 4)) > 0.01, "CASCADE: ULIS 1 heard through ULIS 2's mixer");
        ud_free(u);
    }
    /* fuzz: every parameter at random, random notes and transport; nothing may run away (pluginval does this too) */
    {
        unsigned seed = 1;
        int bad = 0;
        for (int it = 0; it < 300 && !bad; it++) {
            ud_t *u = ud_new(44100);
            for (int k = 0; k < 4; k++) {
                for (int p = 0; p < UD_NPARAM; p++) { seed = seed * 1103515245u + 12345u; ud_param(u, p, (float)(seed >> 8) / 16777216.0f * ud_param_max(p)); }
                for (int q = 0; q < 6; q++) { seed = seed * 1103515245u + 12345u; ud_note_on(u, (int)((seed >> 8) % 128), 0.8f); }
                ud_transport(u, (seed & 1) ? 0.0f : 120.0f, (double)((seed >> 4) % 1000) / 10.0, (int)((seed >> 2) & 1));
                ud_render(u, l, r, l, r, 512);
                for (int i = 0; i < 512; i++) if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 1.5f) bad = 1;
            }
            ud_free(u);
        }
        check(!bad, "fuzz: 300 random patches, nothing runs away");
    }
    free(l); free(r);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        ud_t *w = ud_new(SR);
        float v[UD_NPARAM]; ud_legacy_values(0, v);
        for (int p = 0; p < UD_NPARAM; p++) ud_param(w, p, v[p]);
        for (int m = 0; m < 2; m++) {
            int b = m ? P_PART2 : P_PART1;
            ud_param(w, b + MP_VCA_SRC, (float)VS_ENV2); ud_param(w, b + MP_E2_S, 1.0f); ud_param(w, b + MP_E2_R, 1.0f);
        }
        static float l[SR], r[SR];
        ud_render(w, 0, 0, l, r, SR / 10); ud_note_on(w, 60, 0.8f); ud_render(w, 0, 0, l, r, SR / 2); ud_note_off(w, 60);
        ud_render(w, 0, 0, l, r, SR); ud_render(w, 0, 0, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        char what[100]; snprintf(what, sizeof what, "ENV 2 (VCA) RELEASE at max: still %.4f rms a second after the key", rms);
        check(rms > 0.001, what);
        ud_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[UD_NPARAM];
        for (int k = 0; k < UD_NLEGACY; k++) {
            int k2 = (k + 1) % UD_NLEGACY;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                ud_t *w = ud_new(SR);
                ud_legacy_values(pass ? k2 : k, hv);
                for (int i = 0; i < UD_NPARAM; i++) ud_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; ud_render(w, 0, 0, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { ud_note_on(w, 60, 0.8f); ud_note_on(w, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; ud_render(w, 0, 0, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { ud_legacy_values(k2, hv); for (int i = 0; i < UD_NPARAM; i++) ud_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; ud_render(w, 0, 0, hl, hr, m); M -= m; t += m; }
                        ud_note_off(w, 60); ud_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    ud_render(w, 0, 0, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                ud_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 1e-4) printf("FAIL held %s\n", what);
            check(a <= b * 2.0 + 1e-4, what);
        }
    }
    /* idle: no key, nothing at the input, the effects gone - silence costs (almost) nothing, a key sounds at once */
    {
        ud_t *z = ud_new(48000);
        static float l[256], r[256];
        ud_note_on(z, 60, 0.9f);
        for (int i = 0; i < 48000; i += 256) ud_render(z, NULL, NULL, l, r, 256);
        ud_note_off(z, 60);
        for (int i = 0; i < 48000 * 60; i += 256) ud_render(z, NULL, NULL, l, r, 256);
        clock_t c0 = clock();
        for (int i = 0; i < 48000 * 10; i += 256) ud_render(z, NULL, NULL, l, r, 256);
        double idle = (double)(clock() - c0) / CLOCKS_PER_SEC / 10.0 * 100.0;
        ud_note_on(z, 60, 0.9f);
        float pk = 0.0f;
        for (int b = 0; b < 40; b++) { ud_render(z, NULL, NULL, l, r, 256); for (int i = 0; i < 256; i++) pk = fmaxf(pk, fabsf(l[i])); }
        char what[160];
        snprintf(what, sizeof what, "idle: %.2f %% of one core; a key after a minute of silence: peak %.3f", idle, pk);
        check(idle < 0.5 && pk > 0.01f, what);
        ud_free(z);
    }
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    #define NOTE(n_) ud_note_on(w, n_, 0.9f)
    /* crackle and NaN check (as pluginval does): every parameter at random, presets and automation; a NaN fails */
    {
        unsigned seed = 0x1234567u;
        #define RNDU() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
        #define RNDV(p_) (ud_param_info(p_)->count > 1 ? (float)(int)(RNDU() * ud_param_info(p_)->count * 0.999f) : RNDU())
        int nanAt = -1;
        static float fl[64], fr[64], pv[UD_NPARAM];
        for (int it = 0; it < 120; it++) {
            ud_t *w = ud_new(48000.0f);
            ud_legacy_values(it % UD_NLEGACY, pv);
            for (int i = 0; i < UD_NPARAM; i++) ud_param(w, i, it >= 30 ? RNDV(i) : pv[i]);
            NOTE(48); NOTE(55); NOTE(60); NOTE(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = (int)(RNDU() * UD_NPARAM) % UD_NPARAM; ud_param(w, k, RNDV(k)); }
                ud_render(w, NULL, NULL, fl, fr, 64);
                for (int i = 0; i < 64; i++)
                    if ((!isfinite(fl[i]) || !isfinite(fr[i])) && nanAt < 0) nanAt = it;
            }
            ud_free(w);
        }
        if (nanAt >= 0) { printf("FAIL: fuzz: NaN or infinity (run %d)\n", nanAt); fails++; }
        #undef RNDU
        #undef RNDV
    }
    /* clicks: a switch while a chord sounds (a wave, the effects in and out, a cutoff jump). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct { const char *what; int p; float from, to; } evs[] = {
            {"DRIVE ON", PP(0, MP_DRV_ON), 0.0f, 1.0f}, {"DRIVE", PP(0, MP_DRV_DRIVE), 0.0f, 1.0f},
            {"WAVE", PP(0, MP_O1_WAVE), 0.0f, 1.0f},
            {"CHORUS IN", PP(0, MP_CH_MIX), 0.0f, 0.8f},
            {"CHORUS OUT", PP(0, MP_CH_MIX), 0.8f, 0.0f},
            {"CUTOFF jump", PP(0, MP_CUTOFF), 1.0f, 0.5f}
        };
        static float cl[48000], cr[48000], pv[UD_NPARAM];
        float worst = 0.0f;
        const char *worstWhat = "";
        for (unsigned e = 0; e < sizeof evs / sizeof evs[0]; e++) {
            ud_t *w = ud_new(48000.0f);
            ud_legacy_values(0, pv);
            pv[evs[e].p] = evs[e].from;
            for (int i = 0; i < UD_NPARAM; i++) ud_param(w, i, pv[i]);
            NOTE(48); NOTE(55); NOTE(60);
            const int W = 64;
            #define HF(w_) ({ double s_ = 0; for (int i_ = (w_) * W + 2; i_ < ((w_) + 1) * W; i_++) { float a_ = cl[i_] - 2 * cl[i_ - 1] + cl[i_ - 2], b_ = cr[i_] - 2 * cr[i_ - 1] + cr[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
            for (int k = 0; k < 24000; k += 1000) ud_render(w, NULL, NULL, cl, cr, 1000);
            ud_render(w, NULL, NULL, cl, cr, 1777);
            double bef[64]; int nb = 0;
            for (int q = 0; q < 1777 / W; q++) bef[nb++] = HF(q);
            ud_param(w, evs[e].p, evs[e].to);
            ud_render(w, NULL, NULL, cl, cr, 4800);
            double burst = 0, aft[64]; int na = 0;
            for (int q = 0; q < 720 / W + 1; q++) if (HF(q) > burst) burst = HF(q);
            for (int q = 1440 / W; q < 3840 / W; q++) aft[na++] = HF(q);
            #undef HF
            /* the medians */
            for (int i = 0; i < nb; i++) for (int j = i + 1; j < nb; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
            for (int i = 0; i < na; i++) for (int j = i + 1; j < na; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
            double usual = (bef[nb / 2] > aft[na / 2] ? bef[nb / 2] : aft[na / 2]) + 1e-9;
            if (bef[nb - 1] / 4 > usual) usual = bef[nb - 1] / 4;
            if (aft[na - 1] / 4 > usual) usual = aft[na - 1] / 4;   /* (a driven wave's own edges, after) */   /* (a sharp low wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            printf("  click %-16s %.1f x\n", evs[e].what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = evs[e].what; }
            ud_free(w);
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 20.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
    }
    #undef NOTE

    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        const int n_ = 24000;
        float *l1 = malloc(sizeof(float) * n_), *r1 = malloc(sizeof(float) * n_), *l2 = malloc(sizeof(float) * n_), *r2 = malloc(sizeof(float) * n_);
        double res[4] = { 0, 0, 0, 0 };
        for (int t = 0; t < 4; t++) {
            for (int pass = 0; pass < 2; pass++) {
                ud_t *w = with_preset(0);
                ud_mpe(w, t < 3);
                ud_note_on_ch(w, 60, 0.8f, 3);
                if (pass) {
                    if (t == 0) { ud_bend_ch(w, 0.5f, 2); ud_slide(w, 2, 0.0f); }
                    if (t == 1) ud_bend_ch(w, 0.5f, 3);
                    if (t == 2) ud_slide(w, 3, 0.0f);
                    if (t == 3) ud_bend_ch(w, 0.5f, 2);
                }
                for (int i = 0; i < n_; i += 256) ud_render(w, 0, 0, (pass ? l2 : l1) + i, (pass ? r2 : r1) + i, n_ - i < 256 ? n_ - i : 256);
                ud_free(w);
            }
            for (int i = 0; i < n_; i++) res[t] += fabs((double)l1[i] - l2[i]);
        }
        printf("  MPE: other channel %.6f, own bend %.2f, own slide %.2f, MPE off %.2f\n", res[0], res[1], res[2], res[3]);
        if (!(res[0] < 1e-6)) { printf("FAIL: MPE: another channel moved the note\n"); fails++; }
        if (!(res[1] > 1.0)) { printf("FAIL: MPE: the note's own bend did nothing\n"); fails++; }
        if (!(res[2] > 0.1)) { printf("FAIL: MPE: the note's own slide did nothing\n"); fails++; }
        if (!(res[3] > 1.0)) { printf("FAIL: MPE off: a bend should move every note\n"); fails++; }
        free(l1); free(r1); free(l2); free(r2);
    }
    /* VOICE LIMIT: turned down while they sound, the voices above it go; then never more than that, and never silence */
    {
        static float vl[512], vr[512];
        ud_t *w = ud_new(48000);
        for (int k = 0; k < UD_VOICES; k++) ud_note_on(w, 36 + k * 2, 0.8f);
        for (int i = 0; i < 30; i++) ud_render(w, 0, 0, vl, vr, 512);
        const int all = ud_sounding(w);
        ud_voice_limit(w, 3);
        for (int i = 0; i < 1500; i++) ud_render(w, 0, 0, vl, vr, 512);
        const int few = ud_sounding(w);
        printf("  voice limit: %d voices, 3 with the limit at 3: %d\n", all, few);
        check(all > 3 && few >= 1 && few <= 3, "voice limit 3 while more keys sound");
        for (int k = 0; k < UD_VOICES; k++) ud_note_off(w, 36 + k * 2);
        int ok = 1, heard = 1;
        for (int cap = 1; cap <= 5; cap++) {
            ud_voice_limit(w, cap);
            for (int k = 0; k < 9; k++) {
                ud_note_on(w, 40 + k * 3, 0.8f);
                for (int i = 0; i < 6; i++) ud_render(w, 0, 0, vl, vr, 512);
                if (k & 1) ud_note_off(w, 40 + k * 3);
            }
            for (int i = 0; i < 400; i++) ud_render(w, 0, 0, vl, vr, 512);
            if (ud_sounding(w) > cap) { ok = 0; printf("  limit %d: %d voices\n", cap, ud_sounding(w)); }
            float pk = 0;
            for (int i = 0; i < 20; i++) { ud_render(w, 0, 0, vl, vr, 512); for (int s = 0; s < 512; s++) if (!(fabsf(vl[s]) <= pk)) pk = fabsf(vl[s]); }
            if (!(pk > 0.001f && pk < 2.0f)) { heard = 0; printf("  limit %d: peak %f\n", cap, pk); }
            for (int k = 0; k < 9; k++) ud_note_off(w, 40 + k * 3);
        }
        for (int i = 0; i < 400; i++) ud_render(w, 0, 0, vl, vr, 512);
        check(ok, "voice limit 1 .. 5: never more voices");
        check(heard, "voice limit 1 .. 5: always a sound");
        ud_voice_limit(w, UD_VOICES);
        for (int k = 0; k < UD_VOICES; k++) ud_note_on(w, 36 + k * 2, 0.8f);
        for (int i = 0; i < 30; i++) ud_render(w, 0, 0, vl, vr, 512);
        check(ud_sounding(w) == all, "voice limit off again: all the voices are back");
        ud_free(w);
    }
    return fails ? 1 : 0;
}
