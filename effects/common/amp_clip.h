#ifndef FROST_AMP_CLIP_H
#define FROST_AMP_CLIP_H
#include "filters.h"
/* Shared 2x amp-stage arithmetic; no state or new oversampling buffers. */
#if defined(__GNUC__) && !defined(__clang__)
#define FROST_AMP_CLIP_OPT __attribute__((optimize("fp-contract=off")))
#else
#define FROST_AMP_CLIP_OPT
#endif
/* Two soft clips (x(27+x^2)/(27+9x^2), +-1 beyond +-3) sharing one divide:
 * a/b, c/d = a*d/(b*d), c*b/(b*d). Same curve as frost_soft_clip within
 * float rounding; the denominators stay in [27,108], so b*d cannot overflow. */
FROST_FINLINE FROST_AMP_CLIP_OPT void frost_amp_clip2(float *u, float *v)
{
    float x = *u;
    float y = *v;
    float nx;
    float dx;
    float ny;
    float dy;
    float r;
    if (x > 3.0f) {
        nx = 1.0f;
        dx = 1.0f;
    } else if (x < -3.0f) {
        nx = -1.0f;
        dx = 1.0f;
    } else {
        float x2 = x * x;
        nx = x * (27.0f + x2);
        dx = 27.0f + 9.0f * x2;
    }
    if (y > 3.0f) {
        ny = 1.0f;
        dy = 1.0f;
    } else if (y < -3.0f) {
        ny = -1.0f;
        dy = 1.0f;
    } else {
        float y2 = y * y;
        ny = y * (27.0f + y2);
        dy = 27.0f + 9.0f * y2;
    }
    r = 1.0f / (dx * dy);
    *u = nx * dy * r;
    *v = ny * dx * r;
}
/* Power stage with the sag (2026-12-24): the stage plays clip(P u / den), den = 1 + sag*envelope >=
 * 1, and its divide also does the sag's, so a sample has one divide fewer (amp heads, SL-100). Same
 * curve and means as clip(c u) with c = P/den, in other float roundings. Clean: with U = P u,
 * clip(U/den) = U (27 den^2 + U^2) / (den (27 den^2 + 9 U^2)), a rail when |U| > 3 den; the two
 * substeps share the reciprocal as frost_amp_clip2 does (denominators below 2e3 for den < 2). */
FROST_FINLINE FROST_AMP_CLIP_OPT void
frost_amp_clip2_sag(float *u, float *v, float power, float den)
{
    float x = *u * power;
    float y = *v * power;
    float d2 = 27.0f * den * den;
    float lim = 3.0f * den;
    float nx;
    float dx;
    float ny;
    float dy;
    float r;
    if (x > lim) {
        nx = 1.0f;
        dx = 1.0f;
    } else if (x < -lim) {
        nx = -1.0f;
        dx = 1.0f;
    } else {
        float x2 = x * x;
        nx = x * (d2 + x2);
        dx = den * (d2 + 9.0f * x2);
    }
    if (y > lim) {
        ny = 1.0f;
        dy = 1.0f;
    } else if (y < -lim) {
        ny = -1.0f;
        dy = 1.0f;
    } else {
        float y2 = y * y;
        ny = y * (d2 + y2);
        dy = den * (d2 + 9.0f * y2);
    }
    r = 1.0f / (dx * dy);
    *u = nx * dy * r;
    *v = ny * dx * r;
}
/* Factor the original input out of clip(x+b)-clip(b), preserving weak
 * signals below float's resolution around the bias. K and nb describe the
 * fixed bias; their ratios can be hoisted out of the caller's sample loop.
 * Test the biased input's magnitude once, and look at its sign only if it
 * clips. Both clip limits and the shared reciprocal stay the same. */
FROST_FINLINE FROST_AMP_CLIP_OPT void
frost_amp_clip2b(float *u, float *v, float bias, float K, float nb)
{
    float in = *u;
    float x = in + bias;
    float nx;
    float dx;
    float ny;
    float dy;
    float r;
    float skew = 216.0f * bias / K;
    float zero = nb / K;
    if (__builtin_fabsf(x) > 3.0f) {
        nx = (x > 0.0f ? 1.0f : -1.0f) - zero;
        dx = 1.0f;
    } else {
        float x2 = x * x;
        nx = in * (27.0f + x2 - skew * (x + bias));
        dx = 27.0f + 9.0f * x2;
    }
    in = *v;
    x = in + bias;
    if (__builtin_fabsf(x) > 3.0f) {
        ny = (x > 0.0f ? 1.0f : -1.0f) - zero;
        dy = 1.0f;
    } else {
        float x2 = x * x;
        ny = in * (27.0f + x2 - skew * (x + bias));
        dy = 27.0f + 9.0f * x2;
    }
    r = 1.0f / (dx * dy);
    *u = nx * dy * r;
    *v = ny * dx * r;
}
#endif
