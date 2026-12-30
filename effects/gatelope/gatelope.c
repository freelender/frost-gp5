/* ========================================
 *  GATELOPE: adapted from Airwindows Gatelope
 *  Copyright (c) airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "gatelope.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_gatelope_reset(FrostGatelope *s)
{
    s->hp[1] = 0.0f;
    s->hp[0] = 0.0f;
    s->lp[1] = 0.0f;
    s->lp[0] = 0.0f;
    s->bass = 0.0f;
    s->gap = 1.0f;
    s->count = 0u;
}

static inline __attribute__((always_inline)) float gl_flush(float v)
{
    return (v < 1e-15f && v > -1e-15f) ? 0.0f : v;
}

FROST_HOT FROST_NOINLINE FROST_OVL(gatelope) void frost_gatelope_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostGatelope *s = (FrostGatelope *)state;
    unsigned i;
    unsigned cnt = s->count;
    const float A = frost_clampf(p[0] * 0.01f, 0.0f, 1.0f);
    const float B
    = 1.0f - frost_clampf(p[1] * 0.01f, 0.0f, 1.0f);
    const float C = 1.0f - frost_clampf(p[2] * 0.01f, 0.0f, 1.0f);
    const float D = frost_clampf(p[3] * 0.01f, 0.0f, 1.0f);
    const float wet = frost_clampf(p[4] * 0.01f, 0.0f, 1.0f);
    const float dry = 1.0f - wet;
    const float threshold = A * A * A;
    const float et = B
    *B
    *(1.0f / 4567.07483f);
    const float eb = C * C * (1.0f / 8916.46259f);
    /* the original's divisors 1 + e, inverted per block; bstep = 1 - 1 / (1 + eb) */
    const float tdec = 1.0f / (1.0f + et);
    const float bstep = eb / (1.0f + eb);
    const float dgap = tdec / (1.0f + eb);
    const float bgap = tdec * bstep;
    const float slow = D * D * D * 2.75625f + 0.00275625f;
    float bass = s->bass;
    float gap = s->gap;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        const unsigned b = cnt & 1u;
        const float xi = x[i];
        const float a = xi < 0.0f ? -xi : xi;
        float lp = s->lp[b];
        float hp = s->hp[b];
        float treble;
        float w;
        if (a > threshold) {
            float att = slow - a * slow * 0.5f;
            att = att < 0.0f ? 0.0f : att; /* louder notes open more gently */
            treble = bass + gap + att;
            treble = treble > 2.0f ? 2.0f : treble;
            bass -= att + att;
            bass = bass < 0.0f ? 0.0f : bass;
            gap = treble - bass;
            s->lp[b ^ 1u] = xi;
            s->hp[b ^ 1u] = 0.0f;
            lp = xi;
            hp = 0.0f; /* both banks restart on the note */
        } else {
            /* treble = (treble - bass) / tdec + bass, then bass = (bass - treble) / bdec + treble:
             * the gap shrinks by both factors and bass moves up by part of it. */
            bass += gap * bgap;
            gap *= dgap;
        }
        treble = bass + gap;
        lp = treble >= 1.0f ? xi : lp + treble * (xi - lp);
        if (bass > 1.0f) {
            gap += bass - 1.0f;
            bass = 1.0f;
        } /* the corner is held, treble stays where it was */
        hp = bass > 0.0f ? hp + bass * (xi - hp) : 0.0f;
        w = gap > 1e-4f ? lp - hp : 0.0f; /* shut once the corners are within 1e-4 */
        s->lp[b] = lp;
        s->hp[b] = hp;
        y[i] = dry * xi + wet * w;
        ++cnt;
        if (!(cnt & 63u)) {
            s->lp[0] = gl_flush(s->lp[0]);
            s->lp[1] = gl_flush(s->lp[1]);
            s->hp[0] = gl_flush(s->hp[0]);
            s->hp[1] = gl_flush(s->hp[1]);
            gap = gl_flush(gap);
        }
    }
    s->bass = bass;
    s->gap = gap;
    s->count = cnt;
}
FROST_NOINLINE FROST_OVL(gatelope)
float frost_gatelope_sample(FrostGatelope *s, float x, const float *p)
{
    float y;
    frost_gatelope_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
