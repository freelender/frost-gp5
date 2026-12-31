#include "../../engine/graphic_eq.h"
#include "parametric_eq.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../common/eq_section.h"
#include "../common/df2t_bell.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_parametric_eq_reset(FrostParametricEq *s)
{
    memset(s, 0, sizeof(*s));
}

/* Up to three TPT sections; shelves have fixed Q=1/sqrt(2). Control preparation
 * is outside the sample loop, with a 32-sample clock for exact partition
 * independence. Shapes clear only their band's history. No allocation. */
FROST_HOT FROST_NOINLINE FROST_OVL(parametric_eq) static void peq_block(FrostParametricEq *s,
                                                                        const float *x,
                                                                        float *y,
                                                                        unsigned n,
                                                                        const float *p,
                                                                        unsigned bands,
                                                                        unsigned dedicated)
{
    unsigned pos = 0;
    unsigned i;
    unsigned j;
    while (pos < n) {
        unsigned count = 32u - (s->tick & 31u);
        unsigned update = !(s->tick & 31u);
        unsigned shelves = dedicated ? 0u : (unsigned)frost_clampf(p[0], 0.0f, (float)bands);
        if (count > n - pos) {
            count = n - pos;
        }
        for (j = 0; j < count; ++j) {
            y[pos + j] = x[pos + j];
        }
        for (i = 0; i < bands; ++i) {
            FrostParametricEqBand *b = &s->band[i];
            const float *v = p + 3u * i + (dedicated ? 0u : 1u);
            /* Treat the lower half of the first detent as off during a smoothed edit. */
            if (dedicated && v[1] < 0.05f) {
                b->valid = 0;
                continue;
            }
            const unsigned shelf = frost_peq_band_is_shelf(shelves, i, bands);
            unsigned type = FROST_PEQ_BELL;
            if (dedicated) {
                type = FROST_PEQ_LOW_SHELF + i;
            } else if (shelf) {
                type = v[0] >= 0.5f && v[0] <= 1.5f ? FROST_PEQ_HIGH_SHELF : FROST_PEQ_LOW_SHELF;
            }
            const float frequency = v[dedicated ? 0u : 1u];
            const float gain = v[2];
            const float qvalue = dedicated      ? v[1]
                                 : shelf        ? 0.70710678f
                                 : v[0] < 25.0f ? 0.71f
                                                : v[0] * 0.01f;
            unsigned changed = !b->valid || (float)type != b->last[0];
            if (changed) {
                b->z[1] = 0.0f;
                b->z[0] = 0.0f;
            }
            if (changed || (update && (frequency != b->last[1] || gain != b->last[2] ||
                                       qvalue != b->last[3]))) {
                float hz = frost_clampf(frequency, 20.0f, 18000.0f);
                float db = frost_clampf(gain, -18.0f, 18.0f);
                float q = frost_clampf(qvalue, 0.25f, 10.0f);
                float phase = hz * (0.5f / FROST_FS);
                float A = frost_db_to_gain(db * 0.5f);
                float rootA = type == FROST_PEQ_BELL ? 1.0f : frost_db_to_gain(db * 0.25f);
                float g = frost_sin01(phase) / frost_sin01(phase + 0.25f);
                const float damping =
                    dedicated ? frost_eq_shelf_damping(A, frost_clampf(qvalue, 0.1f, 1.0f))
                              : 1.0f / q;
                FrostEqCoefficients c = frost_eq_prepare(g, damping, A, rootA, type);
                b->g = c.g;
                b->a = c.a;
                b->m[0] = c.m0;
                b->m[1] = c.m1;
                b->m[2] = c.m2;
                b->last[0] = (float)type;
                b->last[1] = frequency;
                b->last[2] = gain;
                b->last[3] = qvalue;
                b->valid = 1u;
            }
            {
                float z0 = b->z[0];
                float z1 = b->z[1];
                float g = b->g;
                float a = b->a;
                float m0 = b->m[0];
                float m1 = b->m[1];
                float m2 = b->m[2];
                for (j = 0; j < count; ++j) {
                    y[pos + j] = frost_eq_section(y[pos + j], &z0, &z1, g, a, m0, m1, m2);
                }
                b->z[0] = z0;
                b->z[1] = z1;
            }
        }
        s->tick += count;
        pos += count;
        if (!(s->tick & 31u)) {
            for (i = 0; i < bands; ++i) {
                for (j = 0; j < 2u; ++j) {
                    if (s->band[i].z[j] < 1e-20f && s->band[i].z[j] > -1e-20f) {
                        s->band[i].z[j] = 0.0f;
                    }
                }
            }
        }
    }
}
#define FROST_PEQ_ENTRY(name, count, shelf)                                                        \
    FROST_HOT FROST_NOINLINE FROST_OVL(parametric_eq) void frost_##name##_block(                   \
        void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)   \
    {                                                                                              \
        (void)p_start;                                                                             \
        peq_block(state, x, y, n, p, count, shelf);                                                \
    }                                                                                              \
    FROST_HOT FROST_NOINLINE FROST_OVL(parametric_eq)                                              \
    float frost_##name##_sample(FrostParametricEq *s, float x, const float *p)                     \
    {                                                                                              \
        float y;                                                                                   \
        frost_##name##_block(s, &x, &y, 1u, p, 0);                                                 \
        return y;                                                                                  \
    }
FROST_PEQ_ENTRY(parametric_eq, 3u, 0u)
FROST_PEQ_ENTRY(peq1, 1u, 0u)
FROST_PEQ_ENTRY(peq2, 2u, 0u)
FROST_PEQ_ENTRY(lh_shelf, 2u, 1u)
#undef FROST_PEQ_ENTRY

void frost_graphic_eq_reset(FrostGraphicEq *s)
{
    memset(s, 0, sizeof(*s));
}

#define FROST_GRAPHIC_COEFFICIENT(hz, g, k, label) {g, k},
#define FROST_GRAPHIC_TABLE(name, count, GTR, BASS)                                                \
    static const volatile float name##_bands[2][count][2] FROST_XRODATA = {                        \
        {GTR(FROST_GRAPHIC_COEFFICIENT)}, {BASS(FROST_GRAPHIC_COEFFICIENT)}};
FROST_GRAPHIC_TABLE(ge3, 3, FROST_GE3_GTR, FROST_GE3_BASS)
FROST_GRAPHIC_TABLE(ge5, 5, FROST_GE5_GTR, FROST_GE5_BASS)
FROST_GRAPHIC_TABLE(ge7, 7, FROST_GE7_GTR, FROST_GE7_BASS)
static const volatile float basseq_bands[7][2] FROST_XRODATA = {
    FROST_GE7_BASSEQ(FROST_GRAPHIC_COEFFICIENT)};
#undef FROST_GRAPHIC_TABLE
#undef FROST_GRAPHIC_COEFFICIENT

/* gains: one a band. fixed_poles: the table holds the poles' damping, not the bell's inverse Q
 * (BASSEQ). */
FROST_HOT FROST_NOINLINE
FROST_OVL(parametric_eq) static void graphic_eq_block(FrostGraphicEq *s,
                                                      const float *x,
                                                      float *y,
                                                      unsigned n,
                                                      const float *gains,
                                                      float level_db,
                                                      unsigned bands,
                                                      const volatile float (*table)[2],
                                                      unsigned fixed_poles)
{
    unsigned pos = 0;
    const float level = frost_db_to_gain(level_db);
    while (pos < n) {
        const unsigned phase = s->tick & 63u;
        unsigned count = 64u - phase;
        if (count > n - pos) {
            count = n - pos;
        }
        for (unsigned j = 0; j < count; ++j) {
            y[pos + j] = x[pos + j];
        }
        for (unsigned i = 0; i < bands; ++i) {
            const float gain = gains[i];
            if (!phase && (!s->tick || s->gain[i] != gain)) {
                s->gain[i] = gain;
                const float db =
                    bands == 3u ? frost_gain_to_db(frost_clampf(gain, 0.177827941f, 5.623413252f))
                                : gain;
                s->amplitude[i] = frost_db_to_gain(0.5f * db);
            }
            const float g = table[i][0];
            const FrostDf2tBell bell = frost_df2t_bell_prepare(
                g, fixed_poles ? table[i][1] * s->amplitude[i] : table[i][1], s->amplitude[i]);
            float z0 = s->z[i][0];
            float z1 = s->z[i][1];
            for (unsigned j = 0; j < count; ++j) {
                y[pos + j] = frost_df2t_bell_sample(y[pos + j], &z0, &z1, g, bell);
            }
            s->z[i][0] = z0;
            s->z[i][1] = z1;
        }
        for (unsigned j = 0; j < count; ++j) {
            y[pos + j] = frost_rail(y[pos + j] * level, 12.0f);
        }
        s->tick += count;
        pos += count;
        if (!(s->tick & 63u)) {
            for (unsigned i = 0; i < bands; ++i) {
                for (unsigned j = 0; j < 2u; ++j) {
                    if (frost_absf(s->z[i][j]) < 1e-20f) {
                        s->z[i][j] = 0.0f;
                    }
                }
            }
        }
    }
}
#define FROST_GRAPHIC_ENTRY(name, first, level, count, table, fixed_poles)                         \
    FROST_HOT FROST_NOINLINE FROST_OVL(parametric_eq) void frost_##name##_block(                   \
        void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)   \
    {                                                                                              \
        (void)p_start;                                                                             \
        graphic_eq_block(state, x, y, n, p + (first), p[level], count, table, fixed_poles);        \
    }                                                                                              \
    FROST_HOT FROST_NOINLINE FROST_OVL(parametric_eq)                                              \
    float frost_##name##_sample(FrostGraphicEq *s, float x, const float *p)                        \
    {                                                                                              \
        float y;                                                                                   \
        frost_##name##_block(s, &x, &y, 1u, p, 0);                                                 \
        return y;                                                                                  \
    }
/* INSTR, LEVEL, then the bands. Only the older CALIEQ, which nothing offers any more, has its bands
 * first. */
FROST_GRAPHIC_ENTRY(ge3, 2, 1, 3u, ge3_bands[p[0] > 0.5f], 0u)
FROST_GRAPHIC_ENTRY(ge5, 2, 1, 5u, ge5_bands[p[0] > 0.5f], 0u)
FROST_GRAPHIC_ENTRY(ge7, 2, 1, 7u, ge7_bands[p[0] > 0.5f], 0u)
FROST_GRAPHIC_ENTRY(cali_eq_alias, 0, 5, 5u, ge5_bands[p[6] > 0.5f], 0u)
FROST_GRAPHIC_ENTRY(basseq_alias, 1, 0, 7u, basseq_bands, 1u)
#undef FROST_GRAPHIC_ENTRY
#include "../../engine/overlay_far_off.h"
