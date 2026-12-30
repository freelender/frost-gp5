#include "suboct.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float so_flush(float v)
{
    return (v < 1e-20f && v > -1e-20f) ? 0.0f : v;
}
#define SO_HYST 0.002f /* comparator hysteresis */
/* 4-pole Butterworth low-pass at 200 Hz (48 kHz): two RBJ low-pass biquads (Q 0.5412 and 1.3066),
 * transposed direct form II, b2 = b0 and b1 = 2 b0. Literals, not a table: nothing in resident
 * flash. */
static inline __attribute__((always_inline)) float
so_lp(float *z, float x, float b0, float a1, float a2)
{
    float y = b0 * x + z[0];
    z[0] = 2.0f * b0 * x - a1 * y + z[1];
    z[1] = b0 * x - a2 * y;
    return y;
}

void frost_suboct_reset(FrostSubOct *s)
{
    s->z[3] = 0.0f;
    s->z[2] = 0.0f;
    s->z[1] = 0.0f;
    s->z[0] = 0.0f;
    s->hp = 0.0f;
    s->ff2 = -1.0f;
    s->ff1 = -1.0f;
    s->sq = -1.0f;
    s->t2 = 0.0f;
    s->t1 = 0.0f;
    s->dcy = 0.0f;
    s->dcx = 0.0f;
    s->env = 0.0f;
}
/* One block: the knob-derived values are computed once. The per-sample entry
 * is a one-sample block, so both paths use the same arithmetic. */
FROST_HOT FROST_NOINLINE FROST_OVL(suboct) void frost_suboct_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostSubOct *s = (FrostSubOct *)state;
    unsigned i;
    const float direct = p[0] * 0.01f;
    const float o1 = p[1] * 0.01f;
    const float o2 = p[2] * 0.01f;
    /* 80 Hz .. 5.1 kHz */
    const float a_t = frost_onepole(80.0f * frost_exp2(p[3] * 0.06f));
    const float a_hp = frost_onepole(25.0f);
    const float a_att = 1.0f / (0.003f * FROST_FS);
    const float a_rel = 1.0f / (0.040f * FROST_FS);
    float hp = s->hp;
    float z[4] = {s->z[0], s->z[1], s->z[2], s->z[3]};
    float sq = s->sq;
    float ff1 = s->ff1;
    float ff2 = s->ff2;
    float env = s->env;
    float dcx = s->dcx;
    float dcy = s->dcy;
    float t1 = s->t1;
    float t2 = s->t2;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        float xi = x[i];
        float f;
        float ax;
        float o;
        float d;
        hp += a_hp * (xi - hp);
        f = xi - hp;
        f = so_lp(z, f, 0.000167291672f, -1.95210428f, 0.95277345f);
        f = so_lp(z + 2, f, 0.000169638165f, -1.97948519f, 0.98016374f);
        if (sq < 0.0f) {
            /* rising crossing: divide */
            if (f > SO_HYST) {
                sq = 1.0f;
                ff1 = -ff1;
                if (ff1 > 0.0f) {
                    ff2 = -ff2;
                }
            }
        } else if (f < -SO_HYST) {
            sq = -1.0f;
        }
        ax = __builtin_fabsf(xi);
        const float env_coeff = ax > env ? a_att : a_rel;
        env += env_coeff * (ax - env);
        o = (o1 * ff1 + o2 * ff2) * env;
        d = o - dcx + 0.999540616f * dcy;
        dcx = o;
        dcy = d;
        t1 += a_t * (d - t1);
        t2 += a_t * (t1 - t2);
        y[i] = direct * xi + t2;
    }
    s->hp = so_flush(hp);
    s->z[0] = so_flush(z[0]);
    s->z[1] = so_flush(z[1]);
    s->z[2] = so_flush(z[2]);
    s->z[3] = so_flush(z[3]);
    s->sq = sq;
    s->ff1 = ff1;
    s->ff2 = ff2;
    s->env = so_flush(env);
    s->dcx = so_flush(dcx);
    s->dcy = so_flush(dcy);
    s->t1 = so_flush(t1);
    s->t2 = so_flush(t2);
}
FROST_HOT FROST_NOINLINE FROST_OVL(suboct)
float frost_suboct_sample(FrostSubOct *s, float x, const float *p)
{
    float y;
    frost_suboct_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
