#include "acoustic.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_acoustic_reset(FrostAcoustic *s)
{
    memset(s, 0, sizeof(*s));
}
/* Coefficients once a block; frost_svf's divide 1/(1+g(g+damping)) is one of them (h). */
typedef struct {
    float g;
    float h;
    float d;
} AcSvf;
static inline __attribute__((always_inline)) void ac_svf_set(AcSvf *c, float hz, float damping)
{
    c->g = frost_svf_g(hz);
    c->h = 1.0f / (1.0f + c->g * (c->g + damping));
    c->d = damping;
}
static inline __attribute__((always_inline)) float
ac_svf(float *z0, float *z1, float x, const AcSvf *c)
{
    float v1 = (*z0 + c->g * (x - *z1)) * c->h;
    float v2 = *z1 + c->g * v1;
    *z0 = 2.0f * v1 - *z0;
    *z1 = 2.0f * v2 - *z1;
    return v1;
}
/* One call a block: knob and mode values once, states in locals (2026-12-12). The per-sample entry
 * is a one-sample block (bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(acoustic) void frost_acoustic_block(
    void *state, const float *in, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostAcoustic *s = (FrostAcoustic *)state;
    unsigned i;
    const float body = p[0] * 0.01f;
    const float top = p[1] * 0.01f;
    const float mix = p[3] * 0.01f;
    const float level = frost_level(p[4]);
    const int mode = (int)p[2]; /* 0 standard, 1 jumbo, 2 piezo (stored), 3 enhance */
    const float f_att = frost_time_ms(0.5f);
    const float f_rel = frost_time_ms(8.0f);
    const float s_att = frost_time_ms(18.0f);
    const float s_rel = frost_time_ms(65.0f);
    const float body_gain = (0.15f + 1.25f * body) * (mode == 2 ? 0.28f : 1.0f);
    const float low_scale = mode == 1 ? 0.85f : 0.65f;
    const float low_gain = body_gain * low_scale * 0.22f;
    const float wood_gain = body_gain * 0.65f * 0.28f;
    const float box_scale = mode == 2 ? 0.42f : 0.72f;
    const float box_gain = box_scale * 1.1f;
    const float edge_gain = 2.0f * top - 0.65f;
    const float onset_scale = mode == 3 ? 1.5f : 0.55f;
    const float onset_gain = top * onset_scale;
    const float presence_scale = mode == 2   ? 0.65f /* piezo */
                                 : mode == 3 ? 0.35f /* enhance */
                                             : 0.12f;
    const float presence_gain = presence_scale * top * 0.8f;
    const float excite_scale = mode == 3 ? 0.45f : 0.25f;
    const float excite_gain = top * excite_scale;
    AcSvf low;
    AcSvf wood;
    AcSvf box;
    AcSvf pres;
    float z0 = s->z[0];
    float z1 = s->z[1];
    float z2 = s->z[2];
    float z3 = s->z[3];
    float z4 = s->z[4];
    float z5 = s->z[5];
    float z6 = s->z[6];
    float z7 = s->z[7];
    float hp = s->hp;
    float tp = s->top;
    float air = s->air;
    float el = s->excite_lp;
    float eh = s->excite_hp;
    float eo = s->excite_out;
    float fast = s->fast;
    float slow = s->slow;
    (void)p_start;
    /* Body air/wood modes, driven in parallel. Normalize each band by its
     * damping so BODY changes resonance amount rather than runaway gain.
     * Moderate Q leaves a short woody decay, not a wah-like sustained peak. */
    const float low_hz = mode == 1   ? 95.0f  /* jumbo */
                         : mode == 2 ? 150.0f /* piezo */
                                     : 110.0f;
    ac_svf_set(&low, low_hz, 0.22f);
    const float wood_hz = mode == 1   ? 190.0f /* jumbo */
                          : mode == 2 ? 310.0f /* piezo */
                                      : 235.0f;
    ac_svf_set(&wood, wood_hz, 0.28f);
    const float box_hz = mode == 2 ? 1100.0f : 800.0f;
    ac_svf_set(&box, box_hz, 1.1f);
    const float pres_hz = mode == 2 ? 2400.0f : 3200.0f;
    ac_svf_set(&pres, pres_hz, 0.8f);
    for (i = 0; i < n; ++i) {
        const float dry = in[i];
        float x = frost_hp(&hp, dry, frost_onepole(65.0f));
        float y;
        float a;
        float b;
        float attack;
        float edge;
        float harmonic;
        float r;
        float df;
        y = x - box_gain * ac_svf(&z4, &z5, x, &box) + low_gain * ac_svf(&z0, &z1, x, &low) +
            wood_gain * ac_svf(&z2, &z3, x, &wood) + presence_gain * ac_svf(&z6, &z7, x, &pres);
        /* TOP is soundboard/pick detail, not an unbounded high shelf. The fast
         * and slow followers emphasize note onset without compressing the body.
         * ENHANCE gives more onset/presence; PIEZO has less body and more quack. */
        a = frost_absf(x);
        fast += (a - fast) * (a > fast ? f_att : f_rel);
        slow += (a - slow) * (a > slow ? s_att : s_rel);
        edge = x - frost_lp(&tp, x, frost_onepole(1800.0f));
        /* Gentle, band-limited even-harmonic excitation adds upper detail to a
         * magnetic pickup. Smooth rectification avoids a hard clipping knee;
         * remove its DC and roll off the generated upper band. No noise source.
         * One divide serves this and the onset ratio. */
        a = frost_lp(&el, edge, frost_onepole(2800.0f));
        b = 0.08f + frost_absf(a);
        df = 0.02f + fast;
        r = 1.0f / (b * df);
        attack = frost_clampf((fast - slow) * (b * r), 0.0f, 1.0f);
        harmonic = a * a * (df * r);
        y += (edge_gain + onset_gain * attack) * edge;
        harmonic = frost_hp(&eh, harmonic, frost_onepole(900.0f));
        y += excite_gain * frost_lp(&eo, harmonic, frost_onepole(6500.0f));
        y = frost_lp(&air, y, frost_onepole(12000.0f));
        out[i] = (dry + (y - dry) * mix) * level;
    }
    s->z[0] = z0;
    s->z[1] = z1;
    s->z[2] = z2;
    s->z[3] = z3;
    s->z[4] = z4;
    s->z[5] = z5;
    s->z[6] = z6;
    s->z[7] = z7;
    s->hp = hp;
    s->top = tp;
    s->air = air;
    s->excite_lp = el;
    s->excite_hp = eh;
    s->excite_out = eo;
    s->fast = fast;
    s->slow = slow;
}
FROST_NOINLINE FROST_OVL(acoustic)
float frost_acoustic_sample(FrostAcoustic *s, float x, const float *p)
{
    float y;
    frost_acoustic_block(s, &x, &y, 1u, p, 0);
    return y;
}

#include "../../engine/overlay_far_off.h"
