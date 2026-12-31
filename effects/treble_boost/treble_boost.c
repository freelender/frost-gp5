#include "treble_boost.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_treble_boost_reset(FrostTrebleBoost *s)
{
    memset(s, 0, sizeof(*s));
}
/* 2026-12-24: a block entry, the knob-derived values (and their divides) once a block, the state in
 * locals; the sample entry is a one-sample block. Same arithmetic per sample, the same samples bit
 * for bit. */
FROST_NOINLINE FROST_OVL(treble_boost) void frost_treble_boost_block(
    void *state, const float *x, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostTrebleBoost *s = (FrostTrebleBoost *)state;
    unsigned i;
    const float cutoff = 350.0f + 5.5f * p[1];
    const float drive = 1.0f + 0.35f * p[0];
    const float bias = 0.15f;
    const float a = frost_onepole(cutoff);
    const float rest = frost_germanium_clip(bias);
    const float level = frost_level(p[2]);
    float hp = s->hp;
    float dc = s->dc;
    float lp = s->lp;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        float y = frost_hp(&hp, x[i], a);
        y = frost_germanium_clip(drive * y + bias) - rest;
        y = frost_hp(&dc, y, frost_onepole(25.0f));
        y = frost_lp(&lp, y, frost_onepole(12000.0f));
        out[i] = y * level;
    }
    s->hp = hp;
    s->dc = dc;
    s->lp = lp;
}
FROST_NOINLINE FROST_OVL(treble_boost)
float frost_treble_boost_sample(FrostTrebleBoost *s, float x, const float *p)
{
    float y;
    frost_treble_boost_block(s, &x, &y, 1u, p, 0);
    return y;
}

#include "../../engine/overlay_far_off.h"
