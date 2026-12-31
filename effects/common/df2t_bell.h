#ifndef FROST_DF2T_BELL_H
#define FROST_DF2T_BELL_H
#include "eq_section.h"

typedef struct {
    float a1;
    float a2;
    float mix;
} FrostDf2tBell;

/* The TPT bell's transfer function written as dry plus a DF2T band-pass.
 * With g fixed, normalizing the band-pass and both delay states by 1/a
 * keeps the same state coordinates when gain changes the damping. */
static inline __attribute__((always_inline)) FrostDf2tBell frost_df2t_bell_prepare(float g,
                                                                                   float inverse_q,
                                                                                   float A)
{
    const float k = frost_eq_bell_damping(inverse_q, A);
    const float a = frost_eq_integrator(g, k);
    FrostDf2tBell c = {
        2.0f * a * (g * g - 1.0f), 1.0f - 2.0f * a * g * k, a * frost_eq_bell_mix(k, A * A)};
    return c;
}

static inline __attribute__((always_inline)) float
frost_df2t_bell_sample(float x, float *z1, float *z2, float g, FrostDf2tBell c)
{
    const float in = g * x;
    const float band = in + *z1;
    *z1 = *z2 - c.a1 * band;
    *z2 = -in - c.a2 * band;
    return x + c.mix * band;
}

#endif
