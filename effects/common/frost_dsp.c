#include "frost_dsp.h"
#include "../../engine/hot_code.h"
/* Shared kernels used by many models; kept out of line to bound DSP flash
 * size (inlining them into every model overflowed the GP-5 DSP region). */
/* 26a: one-entry memo. frost_exp2 is pure, so an equal input returns the
 * identical result (equal floats differ only as +/-0, which both map to 1).
 * Per-sample callers with a settled knob (e.g. DS-1 DIST taper) hit it.
 * Initial key 0 -> exact exp2(0) = 1. NaN never compares equal. */
static float frost_exp2_key = 0.0f;
static float frost_exp2_value = 1.0f;
FROST_HOT FROST_CORE FROST_NOINLINE FROST_AUDIO_RAM float frost_exp2(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    int n;
    float f;
    float p;
    float in = x;
    if (x == frost_exp2_key) {
        return frost_exp2_value;
    }
    x = frost_clampf(x, -60.0f, 60.0f);
    n = (int)x;
    if ((float)n > x) {
        --n;
    }
    f = x - (float)n;
    p = 1.0f + f * (0.69314718f +
                    f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
    v.u = (uint32_t)(n + 127) << 23;
    frost_exp2_key = in;
    frost_exp2_value = p * v.f;
    return frost_exp2_value;
}
FROST_HOT FROST_NOINLINE FROST_LARGE_ONLY float frost_log2(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    float m;
    float e;
    if (!(x > 1e-18f)) {
        return -60.0f;
    }
    v.f = x;
    e = (float)((int)((v.u >> 23) & 255u) - 127);
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;
    m = v.f;
    /* log2(m) on [1,2): (m-1)/(m+1) series */
    {
        float r = (m - 1.0f) / (m + 1.0f);
        float r2 = r * r;
        return e + 2.88539008f * r * (1.0f + r2 * (0.33333333f + r2 * (0.2f + r2 * 0.14285714f)));
    }
}
FROST_HOT FROST_NOINLINE FROST_LARGE_ONLY float frost_sin01(float phase)
{
    float t = phase < 0.25f   ? 4.0f * phase
              : phase < 0.75f ? 2.0f - 4.0f * phase
                              : 4.0f * phase - 4.0f;
    float t2 = t * t;
    return t * (1.57079633f +
                t2 * (-0.64596409f + t2 * (0.07969262f + t2 * (-0.00468175f + t2 * 0.00015957f))));
}
FROST_HOT FROST_NOINLINE FROST_LARGE_ONLY float frost_allpass_coef(float hz)
{
    float w = FROST_PI * hz * (1.0f / FROST_FS);
    w = w * (1.0f + w * w * (0.33333333f + w * w * 0.13333333f));
    return (w - 1.0f) / (w + 1.0f);
}
FROST_HOT FROST_CORE FROST_NOINLINE FROST_AUDIO_RAM float frost_soft_clip(float x)
{
    if (x > 3.0f) {
        return 1.0f;
    }
    if (x < -3.0f) {
        return -1.0f;
    }
    {
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

#ifdef FROST_OVERLAYS
/* 31i: absolute call targets for overlay modules (see engine/overlay_far_on.h). */
/* The pointers name LARGE forwarders, so the helpers' own addresses are never
 * taken (that reorders GCC's output near the boot-sensitive region). */
FROST_LARGE_ONLY float frost_ovl_soft_clip(float x);
FROST_LARGE_ONLY float frost_ovl_soft_clip(float x)
{
    return frost_soft_clip(x);
}
FROST_LARGE_ONLY float frost_ovl_exp2(float x);
FROST_LARGE_ONLY float frost_ovl_exp2(float x)
{
    return frost_exp2(x);
}
FROST_LARGE_ONLY float frost_ovl_log2(float x);
FROST_LARGE_ONLY float frost_ovl_log2(float x)
{
    return frost_log2(x);
}
FROST_LARGE_ONLY float frost_ovl_sin01(float x);
FROST_LARGE_ONLY float frost_ovl_sin01(float x)
{
    return frost_sin01(x);
}
FROST_LARGE_ONLY float frost_ovl_allpass_coef(float x);
FROST_LARGE_ONLY float frost_ovl_allpass_coef(float x)
{
    return frost_allpass_coef(x);
}
float (*volatile frost_far_soft_clip)(float) = frost_ovl_soft_clip;
float (*volatile frost_far_exp2)(float) = frost_ovl_exp2;
float (*volatile frost_far_log2)(float) = frost_ovl_log2;
float (*volatile frost_far_sin01)(float) = frost_ovl_sin01;
float (*volatile frost_far_allpass_coef)(float) = frost_ovl_allpass_coef;
#endif
/* 32d: ADAA tails (rare large jumps or mixed regions): F differences; the
 * always-inline helpers handle the common cases themselves. TS and KLON call
 * these on most driven blocks, so they run from LARGE: in dsp-data flash their
 * cost followed the link layout and caused late blocks on route adds. */
/* 2026-12-24 (second efficiency round): both slow paths without logarithms. atanh(t)/t = S(z), z =
 * t^2, |t| <= 0.6: degree-5 fit in z, relative error 3e-7 (the inline paths keep their |t| <= 1/3
 * series). The old F(x)-F(p) differences took two frost_log2 calls each (series error about 1e-5)
 * divided by the step, so a step near the 1e-2 threshold carried errors up to 1.6e-3; float model
 * of the new forms against the exact mean, random steps: soft clip 1.6e-3 -> 9e-7 worst,
 * germanium 5.1e-3 -> 1.9e-6. With a plucked phrase about a third of a driven OCD's or TS's ADAA
 * steps land here (bigger steps than |t| <= 1/3, knee and zero crossings), not only rare large
 * jumps. */
static inline __attribute__((always_inline)) float frost_aa_atanh_s6(float z)
{
    return 1.0f +
           z * (0.333369863f +
                z * (0.198628926f + z * (0.159256891f + z * (0.0287551441f + z * 0.260679529f))));
}
/* Soft clip: the mean over the part of [p,x] inside the knees, (c0+c1)/18 + (8/3) S(t^2)
 * (c0+c1)/(6+c0^2+c1^2) with t = (c1^2-c0^2)/(6+c0^2+c1^2) (|t| <= 9/15 inside), plus the flat
 * rails, over the step. Inside, the step cancels: no threshold and no cancellation. */
static inline __attribute__((always_inline)) float frost_soft_mean_in(float c0, float c1)
{
    float q0 = c0 * c0;
    float q1 = c1 * c1;
    float q = 1.0f / (6.0f + q0 + q1);
    float t = (q1 - q0) * q;
    return (c0 + c1) * (0.0555555556f + 2.66666667f * frost_aa_atanh_s6(t * t) * q);
}
FROST_LARGE_ONLY FROST_NOINLINE FROST_COLD float frost_soft_clip_aa_slow(float x, float p)
{
    float c0;
    float c1;
    float q0;
    float q1;
    float d;
    float rails;
    float e;
    float r;
    float t;
    if (x >= -3.0f && x <= 3.0f && p >= -3.0f && p <= 3.0f) {
        return frost_soft_mean_in(p, x); /* inside: the step cancels */
    }
    if (x > 3.0f && p > 3.0f) {
        return 1.0f;
    }
    if (x < -3.0f && p < -3.0f) {
        return -1.0f;
    }
    c0 = frost_clampf(p, -3.0f, 3.0f);
    c1 = frost_clampf(x, -3.0f, 3.0f);
    d = x - p;
    if (d < 1e-3f && d > -1e-3f) {
        return frost_soft_mean_in(c0, c1); /* a tiny span across a knee */
    }
    {
        const float upper_x = x > 3.0f ? x : 3.0f;
        const float upper_p = p > 3.0f ? p : 3.0f;
        const float lower_x = x < -3.0f ? x : -3.0f;
        const float lower_p = p < -3.0f ? p : -3.0f;
        rails = (upper_x - upper_p) - (lower_x - lower_p);
    }
    if (c0 == -c1) {
        return rails / d; /* rail to rail: the odd curve's integral over [-3,3] is 0 */
    }
    if (d < 0.1f && d > -0.1f) {
        return ((c1 - c0) * frost_soft_mean_in(c0, c1) + rails) /
               d; /* short: no cancellation over d */
    }
    /* Across a knee: the integral inside is (c1^2-c0^2)/18 + (8/3) S(t^2) t, t = (c1^2-c0^2)/e, e =
     * 6+c0^2+c1^2; one divide gives 1/e and 1/d: r = 1/(e d). */
    q0 = c0 * c0;
    q1 = c1 * c1;
    e = 6.0f + q0 + q1;
    r = 1.0f / (e * d);
    t = (q1 - q0) * d * r;
    return ((q1 - q0) * 0.0555555556f + 2.66666667f * frost_aa_atanh_s6(t * t) * t + rails) *
           (e * r);
}
/* Germanium x/(1+|x|), G = |x| - ln(1+|x|), even. With a = |x|, b = |p|, t = (a-b)/(2+a+b):
 * G(x)-G(p) = (a-b)(a+b-2(S(t^2)-1))/(2+a+b). Same sign: the step is +-(a-b); opposite signs (a
 * zero crossing): it is
 * +-(a+b). |t| > 0.6 (a jump of several units) keeps the logarithms. */
FROST_LARGE_ONLY FROST_NOINLINE FROST_COLD float frost_germanium_clip_aa_slow(float x, float p)
{
    float d = x - p;
    float a = x < 0.0f ? -x : x;
    float b = p < 0.0f ? -p : p;
    float s = 2.0f + a + b;
    float e = a - b;
    if (e <= 0.6f * s &&
        e >= -0.6f * s) { /* |t| <= 0.6 tested before the divide, so a large jump pays none */
        float q = 1.0f / s;
        float t = e * q;
        float k = a + b - 2.0f * (frost_aa_atanh_s6(t * t) - 1.0f);
        float y;
        if ((x >= 0.0f) == (p >= 0.0f)) {
            y = k * q;
        } else {
            y = e * k * q / (a + b); /* a+b > 0: p < 0 <= x or x < 0 <= p */
        }
        return x >= 0.0f ? y : -y;
    }
    if (d > 1e-3f * (1.0f + a) || d < -1e-3f * (1.0f + a)) {
        return (frost_germanium_clip_af(x) - frost_germanium_clip_af(p)) / d;
    }
    return frost_germanium_clip(0.5f * (x + p));
}
#ifdef FROST_OVERLAYS
float (*const volatile frost_far_soft_aa_slow)(float, float) = frost_soft_clip_aa_slow;
float (*const volatile frost_far_germanium_aa_slow)(float, float) = frost_germanium_clip_aa_slow;
#endif
/* Out-of-line copies for resident (LARGE) kernels such as DS-1. */
FROST_HOT FROST_LARGE_ONLY FROST_NOINLINE FROST_COLD float frost_soft_clip_aa_call(float *z,
                                                                                   float x)
{
    return frost_soft_clip_aa(z, x);
}
FROST_HOT FROST_LARGE_ONLY FROST_NOINLINE FROST_COLD float frost_hard_clip_aa_call(float *z,
                                                                                   float x)
{
    return frost_hard_clip_aa(z, x);
}
