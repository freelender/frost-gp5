#include "tape_sat.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_tapesat_reset(FrostTapeSat *s)
{
    s->dcy = 0.0f;
    s->dcx = 0.0f;
    s->bump2 = 0.0f;
    s->bump1 = 0.0f;
    s->aa = 0.0f;
    s->lift = 0.0f;
    s->tone = 0.0f;
    s->de = 0.0f;
    s->pre = 0.0f;
}
/* One block: the knob-derived values are computed once. The per-sample entry
 * is a one-sample block, so both paths use the same arithmetic. */
FROST_HOT FROST_NOINLINE FROST_OVL(tapesat) void frost_tapesat_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostTapeSat *s = (FrostTapeSat *)state;
    unsigned i;
    const float pre_amt = 0.7f;
    /* record gain, 0..100 -> 1..27.9 */
    const float record = frost_exp2(p[0] * 0.048f);
    const float bias = frost_clampf(p[1] * 0.01f, 0.0f, 1.0f);
    /* slight even warmth; 100 = symmetric */
    const float bias_off = (1.0f - bias) * 0.10f;
    /* DRIVE makeup: undoes the record gain, with a floor for the saturated range. */
    /* unity at DRIVE 40, 220 Hz, 0.2 peak */
    const float makeup = 0.712f * (1.0f / record + 0.12f);
    const float a_pre = frost_onepole(1500.0f);
    /* Exact inverse of the record shelf u = de_k*x - de_s*pre (pre updated after). */
    const float de_k = 1.0f + pre_amt * (1.0f - a_pre);
    const float de_s = pre_amt * (1.0f - a_pre);
    const float inv_k = 1.0f / de_k;
    const float tone_hz = frost_clampf(2000.0f * frost_exp2(p[2] * 0.033219f), 1000.0f, 20000.0f);
    const float a_tone = frost_onepole(tone_hz);
    const float mix = frost_clampf(p[3] * 0.01f, 0.0f, 1.0f);
    const float level = frost_level(p[4]);
    /* Playback head bump: TPT state-variable band-pass at 85 Hz, Q = 1
     * (k = 1/Q). The band output is added to the direct path: +3 dB at the
     * bump and nothing at DC, so the low end stays tight. */
    const float hb_x = FROST_PI * 85.0f * (1.0f / FROST_FS);
    const float hb_x2 = hb_x * hb_x;
    const float hb_g = hb_x * (1.0f + hb_x2 * (1.0f / 3.0f));
    const float hb_a1 = 1.0f / (1.0f + hb_g * (hb_g + 1.0f));
    const float hb_a2 = hb_g * hb_a1;
    const float hb_a3 = hb_g * hb_a2;
    float pre = s->pre;
    float de = s->de;
    float tone = s->tone;
    float lift = s->lift;
    float aa = s->aa;
    float c1 = s->bump1;
    float c2 = s->bump2;
    float dcx = s->dcx;
    float dcy = s->dcy;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        float xin = x[i];
        float u;
        float sat;
        float wet;
        float d;
        /* Record pre-emphasis: one-pole high shelf (flat at DC, +4.6 dB up top). */
        u = record * (xin + pre_amt * (xin - pre)) + bias_off;
        pre += a_pre * (xin - pre);
        /* Tape saturation. ADAA1 keeps the strong drive from aliasing. */
        sat = frost_soft_clip_aa(&aa, u);
        /* ADAA1 averages two samples (-3.7 dB at 12 kHz): give the top back. */
        lift = 1.5f * sat - 0.5f * lift;
        /* Playback de-emphasis: highs that saturated early stay compressed. */
        wet = (lift + de_s * de) * inv_k;
        de += a_pre * (wet - de);
        /* Head bump. */
        {
            float v3 = wet - c2;
            float v1 = hb_a1 * c1 + hb_a2 * v3;
            float v2 = c2 + hb_a2 * c1 + hb_a3 * v3;
            c1 = 2.0f * v1 - c1;
            c2 = 2.0f * v2 - c2;
            wet += 0.45f * v1;
        }
        /* Gap loss / TONE low-pass. */
        tone += a_tone * (wet - tone);
        wet = tone;
        /* DC blocker: BIAS offsets and the asymmetric loop must not reach the chain. */
        d = wet - dcx + 0.997f * dcy;
        dcx = wet;
        dcy = d;
        wet = d;
        /* MIX and LEVEL; makeup keeps the tape path near the dry level. */
        y[i] = (xin + (makeup * wet - xin) * mix) * level;
    }
    /* Never keep a runaway state (bounded signals keep all of these small). */
    if (!(c1 > -8.0f && c1 < 8.0f && c2 > -8.0f && c2 < 8.0f)) {
        c2 = 0.0f;
        c1 = 0.0f;
    }
    if (!(lift > -4.0f && lift < 4.0f)) {
        lift = 0.0f;
    }
    s->pre = pre;
    s->de = de;
    s->tone = tone;
    s->lift = lift;
    s->aa = aa;
    s->bump1 = c1;
    s->bump2 = c2;
    s->dcx = dcx;
    s->dcy = dcy;
}
FROST_HOT FROST_NOINLINE FROST_OVL(tapesat)
float frost_tapesat_sample(FrostTapeSat *s, float x, const float *p)
{
    float y;
    frost_tapesat_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
