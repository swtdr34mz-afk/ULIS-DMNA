/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The parameters' functions (the tables: params_data.c): the whole table (the part's parameters twice, their names
 * with "ULIS 1" / "ULIS 2" in front, then the shared ones) and the texts the display shows. */
#include "ulis.h"
#include "curves.h"
#include <stdio.h>
#include <string.h>

static ud_param_t table[UD_NPARAM];
static char names[2][MP_COUNT][40];
static int built = 0;

static void build(void)
{
    if (built) return;
    for (int m = 0; m < 2; m++)
        for (int i = 0; i < MP_COUNT; i++) {
            snprintf(names[m][i], sizeof names[m][i], "ULIS %d %s", m + 1, UD_PART_PARAMS[i].name);
            table[PP(m, i)] = UD_PART_PARAMS[i];
            table[PP(m, i)].name = names[m][i];
        }
    for (int i = P_PLAYMODE; i < UD_NPARAM; i++) table[i] = UD_GLOBAL_PARAMS[i - P_PLAYMODE];
    built = 1;
}

const ud_param_t *ud_param_info(int p)
{
    if (p < 0 || p >= UD_NPARAM) return 0;
    build();
    return &table[p];
}

float ud_param_max(int p)
{
    const ud_param_t *i = ud_param_info(p);
    if (!i) return 1;
    return i->kind == PK_CHOICE ? (float)(i->count - 1) : 1.0f;
}

int ud_param_part(int p) { return p < P_PART2 ? 0 : p < P_PLAYMODE ? 1 : -1; }
const char *ud_param_label(int p)
{
    if (p < 0 || p >= UD_NPARAM) return "?";
    return p < P_PLAYMODE ? UD_PART_PARAMS[p % MP_COUNT].name : UD_GLOBAL_PARAMS[p - P_PLAYMODE].name;
}

static void hz_text(float hz, char *out, int len)
{
    if (hz < 10.0f) snprintf(out, (size_t)len, "%.2f Hz", hz);
    else if (hz < 1000.0f) snprintf(out, (size_t)len, "%.0f Hz", hz);
    else snprintf(out, (size_t)len, "%.2f kHz", hz / 1000.0f);
}
static void time_text(float s, char *out, int len)
{
    if (s <= 0.0f) snprintf(out, (size_t)len, "0 ms");
    else if (s < 0.0095f) snprintf(out, (size_t)len, "%.1f ms", s * 1000.0f);
    else if (s < 1.0f) snprintf(out, (size_t)len, "%.0f ms", s * 1000.0f);
    else snprintf(out, (size_t)len, "%.2f s", s);
}
static void note_text(int n, char *out, int len)
{
    static const char *const N[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    snprintf(out, (size_t)len, "%s%d", N[((n % 12) + 12) % 12], n / 12 - 1);
}

void ud_value_text(int i, float v, char *out, int len) { ud_value_text_ex(i, v, 0, out, len); }

void ud_value_text_ex(int i, float v, const float *all, char *out, int len)
{
    const ud_param_t *d = ud_param_info(i);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    if (d->kind == PK_CHOICE) {
        int k = (int)lroundf(v); k = k < 0 ? 0 : k >= d->count ? d->count - 1 : k;
        snprintf(out, (size_t)len, "%s", d->choice[k]);
        return;
    }
    if (d->kind == PK_SWITCH) { snprintf(out, (size_t)len, "%s", v > 0.5f ? "ON" : "OFF"); return; }
    if (i < P_PLAYMODE) {
        switch (i % MP_COUNT) {
        case MP_CUTOFF: hz_text(uc_cutoff(v), out, len); return;
        case MP_E1_A: case MP_E1_D: case MP_E1_R: case MP_E2_A: case MP_E2_D: case MP_E2_R:
        case MP_E3_A: case MP_E3_D: case MP_E3_R: time_text(uc_time(v), out, len); return;
        case MP_E1_H: case MP_L1_DELAY: case MP_L2_DELAY: time_text(uc_hold(v), out, len); return;
        case MP_PORTA: time_text(uc_porta(v), out, len); return;
        case MP_L1_RATE: case MP_L2_RATE: {
            const float *M = all ? all + (i - i % MP_COUNT) : 0;
            int l1 = i % MP_COUNT == MP_L1_RATE, lw = M ? (int)M[MP_L1_WAVE] : L1_SINE;
            if (M && M[l1 ? MP_L1_SYNC : MP_L2_SYNC] > 0.5f && !(l1 && lw >= L1_HF)) {   /* SYNC: the knob picks a division, as the engine does */
                const ud_param_t *dv = ud_param_info(MP_A_DIV);
                int k = dv->count - 1 - (int)lroundf(v * (float)(dv->count - 1));
                snprintf(out, (size_t)len, "%s", dv->choice[k < 0 ? 0 : k]);
                return;
            }
            if (l1) ud_lfo1_text(v, lw, out, len); else hz_text(uc_lfo2(v), out, len);
            return;
        }
        case MP_L1_PHASE: snprintf(out, (size_t)len, "%.0f deg", v * 360.0f); return;
        case MP_O1_TUNE: case MP_O2_TUNE: snprintf(out, (size_t)len, "%+.0f st", uc_tune(v)); return;
        case MP_O1_FINE: case MP_O2_FINE: snprintf(out, (size_t)len, "%+.0f ct", uc_fine(v)); return;
        case MP_DELTA: snprintf(out, (size_t)len, "%+.2f oct", uc_delta(v)); return;
        case MP_EQ_LOW: case MP_EQ_MID: case MP_EQ_HIGH: snprintf(out, (size_t)len, "%+.1f dB", uc_db15(v)); return;
        case MP_EQ_MIDF: hz_text(uc_eqf(v), out, len); return;
        case MP_PAN:
            if (fabsf(v - 0.5f) < 0.005f) snprintf(out, (size_t)len, "C");
            else snprintf(out, (size_t)len, "%s%.0f", v < 0.5f ? "L" : "R", fabsf(uc_bip(v)) * 50.0f);
            return;
        case MP_MX_O1: case MP_MX_O2: case MP_MX_EXT: case MP_RES: case MP_LEVEL: case MP_FXSEND: case MP_CUTOFF + 1000:
            snprintf(out, (size_t)len, "%.1f", v * 10.0f); return;
        default: break;
        }
    } else {
        switch (i) {
        case P_SPLIT: note_text(uc_split(v), out, len); return;
        case P_TEMPO: snprintf(out, (size_t)len, "%.0f BPM", uc_tempo(v)); return;
        case P_TRANSPOSE: snprintf(out, (size_t)len, "%+.0f st", uc_transpose(v)); return;
        case P_RV_PRE: time_text(v * 0.2f, out, len); return;
        case P_FX_BAL: snprintf(out, (size_t)len, "%.0f/%.0f", (1.0f - v) * 127.0f, v * 127.0f); return;
        case P_RND_ULIS: snprintf(out, (size_t)len, "%.0f/%.0f", (1.0f - v) * 100.0f, v * 100.0f); return;
        case P_VOLUME: snprintf(out, (size_t)len, "%.1f", v * 10.0f); return;
        default: break;
        }
    }
    if (d->kind == PK_BIPOLAR) { snprintf(out, (size_t)len, "%+.0f", uc_bip(v) * 100.0f); return; }
    snprintf(out, (size_t)len, "%.0f%%", v * 100.0f);
}

void ud_lfo1_text(float v, int wave, char *out, int len)
{
    if (wave == L1_HFTRK) snprintf(out, (size_t)len, "x%.2f", uc_lfo1(v, wave));
    else hz_text(uc_lfo1(v, wave), out, len);
}
