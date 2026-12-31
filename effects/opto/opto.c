#include "opto.h"
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float op_flush(float v)
{
    return (v < 1e-20f && v > -1e-20f) ? 0.0f : v;
}
#define OP_STEP 8u    /* samples between gain updates (one division each) */
#define OP_DRIVE 1.5f /* WARMTH: the output stage flattens at 1/OP_DRIVE */
#define OP_BIAS 0.15f /* and is slightly uneven: second harmonic */

void frost_opto_reset(FrostOpto *s)
{
    s->slow = 0.0f;
    s->fast = 0.0f;
    s->gt = 1.0f;
    s->g = 1.0f;
    s->cnt = 0;
    s->sc = 0.0f;
    s->dcy = 0.0f;
    s->dcx = 0.0f;
}

/* INSTR BASS: the cell hears the compressed signal above 100 Hz only and both parts attack in 20
 * ms, so a low note's cycles do not ripple the gain. */
FROST_HOT FROST_NOINLINE FROST_OVL(opto) void frost_opto_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostOpto *s = (FrostOpto *)state;
    unsigned i;
    const unsigned bass = frost_bass_on(p[4]);
    /* 0.5: the mean of the two parts */
    const float sens = 0.5f * 0.6f * (frost_exp2(p[0] * 0.08f) - 1.0f);
    const float makeup = frost_db_to_gain(p[1]);
    const float mix = p[2] * 0.01f;
    const float warm = p[3] * 0.01f;
    const float a_att = bass ? 1.0f / (0.020f * FROST_FS) : 1.0f / (0.010f * FROST_FS);
    const float gx = bass ? frost_onepole(100.0f) : 0.0f;
    const float a_fast = 1.0f / (0.060f * FROST_FS);
    const float a_slow = 1.0f / (1.2f * FROST_FS);
    const float c0 = frost_hard_clip(OP_BIAS);
    const float cs = 1.0f / (OP_DRIVE * (1.0f - OP_BIAS * OP_BIAS)); /* unity for small signals */
    float fast = s->fast;
    float slow = s->slow;
    float g = s->g;
    float gt = s->gt;
    float dg = (gt - g) * (1.0f / OP_STEP);
    float dcx = s->dcx;
    float dcy = s->dcy;
    float sc = s->sc;
    unsigned cnt = s->cnt;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        float xi = x[i];
        float v;
        float ax;
        float w;
        if (!cnt) {
            float over = sens * (fast + slow);
            cnt = OP_STEP;
            g = gt;
            gt = 1.0f / (1.0f + over * (1.0f + 0.3f * over));
            dg = (gt - g) * (1.0f / OP_STEP);
        }
        v = xi * (gt - dg * (float)(int)cnt);
        --cnt;
        if (bass) {
            ax = __builtin_fabsf(frost_bass_split(&sc, v, gx));
        } else {
            ax = __builtin_fabsf(v);
        }
        {
            const float fast_coef = ax > fast ? a_att : a_fast;
            const float slow_coef = ax > slow ? a_att : a_slow;
            fast += fast_coef * (ax - fast);
            slow += slow_coef * (ax - slow);
        }
        w = v * makeup;
        if (warm > 0.0f) {
            float d = cs * (frost_hard_clip(w * (OP_DRIVE * 0.66666667f) + OP_BIAS) - c0) - w;
            dcy = d - dcx + 0.998f * dcy;
            dcx = d;
            w += warm * dcy;
        }
        y[i] = xi + mix * (w - xi);
    }
    if (!(warm > 0.0f)) {
        dcy = 0.0f;
        dcx = 0.0f;
    }
    s->fast = op_flush(fast);
    s->slow = op_flush(slow);
    s->g = g;
    s->gt = gt;
    s->cnt = cnt;
    s->dcx = op_flush(dcx);
    s->dcy = op_flush(dcy);
    if (bass) {
        s->sc = op_flush(sc);
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(opto)
float frost_opto_sample(FrostOpto *s, float x, const float *p)
{
    float y;
    frost_opto_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
