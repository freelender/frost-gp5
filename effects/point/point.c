/* ========================================
 *  POINT: adapted from Airwindows Point
 *  Copyright (c) 2016 airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "point.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_point_reset(FrostPoint *s)
{
    s->nob[1] = 0.0f;
    s->nob[0] = 0.0f;
    s->nib[1] = 0.0f;
    s->nib[0] = 0.0f;
    s->count = 0u;
}

static inline __attribute__((always_inline)) float pt_flush(float v)
{
    return v < 1e-15f ? 0.0f : v;
} /* followers are never negative */
/* 1 / x for x >= 1e-12: the float's bits give a first guess within 12 %, two Newton steps
 * bring it within 2e-4. No division. */
static inline __attribute__((always_inline)) float pt_rcp(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    float r;
    v.f = x;
    v.u = 0x7EF311C7u - v.u;
    r = v.f;
    r = r * (2.0f - x * r);
    return r * (2.0f - x * r);
}

FROST_HOT FROST_NOINLINE FROST_OVL(point) void frost_point_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostPoint *s = (FrostPoint *)state;
    unsigned i;
    unsigned cnt = s->count;
    const float pt = frost_clampf(p[0] * 0.01f, -1.0f, 1.0f);
    const float C = frost_clampf(p[1] * 0.01f, 0.0f, 1.0f);
    const float level = frost_level(p[2]);
    /* The original: nibDiv = 1 / (C + 0.2)^7 and a follower step v = (v + |x| / div) / (1 + 1 /
     * div), that is v += c (|x| - v) with c = 1 / (div + 1). nobDiv = nibDiv / (1.001 - POINT)
     * above 0, nibDiv (1.001 - (0.75 POINT)^2) below. */
    const float q = C + 0.2f;
    const float q2 = q * q;
    const float q7 = 0.91875f * q2 * q2 * q2 * q;
    /* nobDiv / nibDiv (per block) */
    const float m = pt > 0.0f ? 1.0f / (1.001f - pt) : 1.001f - 0.5625f * pt * pt;
    const float c_nib = q7 / (1.0f + q7);
    const float c_nob = q7 / (m + q7);
    (void)p_start;
    for (i = 0; i < n; ++i) {
        const unsigned b = cnt & 1u;
        const float xi = x[i];
        const float a = xi < 0.0f ? -xi : xi;
        float nib = s->nib[b];
        float nob = s->nob[b];
        float g;
        nib += c_nib * (a - nib);
        nob += c_nob * (a - nob);
        {
            const float divisor = nob > 1e-12f ? nob : 1e-12f;
            g = nib * pt_rcp(divisor);
        }
        g = g > 8.0f ? 8.0f : g;
        s->nib[b] = nib;
        s->nob[b] = nob;
        y[i] = level * g * xi;
        ++cnt;
        if (!(cnt & 63u)) {
            s->nib[0] = pt_flush(s->nib[0]);
            s->nib[1] = pt_flush(s->nib[1]);
            s->nob[0] = pt_flush(s->nob[0]);
            s->nob[1] = pt_flush(s->nob[1]);
        }
    }
    s->count = cnt;
}
FROST_NOINLINE FROST_OVL(point)
float frost_point_sample(FrostPoint *s, float x, const float *p)
{
    float y;
    frost_point_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
