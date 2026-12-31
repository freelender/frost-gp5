#ifndef FROST_EQ_SECTION_H
#define FROST_EQ_SECTION_H

/* Topology-preserving EQ section. g sets frequency and a incorporates Q.
 * The output mix selects a bell (dry + band-pass) or a shelf. */
static inline __attribute__((always_inline)) float
frost_eq_section(float x, float *z0, float *z1, float g, float a, float m0, float m1, float m2)
{
    float band = (*z0 + g * (x - *z1)) * a;
    float low = *z1 + g * band;
    *z0 = 2.0f * band - *z0;
    *z1 = 2.0f * low - *z1;
    return m0 * x + m1 * band + m2 * low;
}

static inline __attribute__((always_inline)) float frost_eq_bell_mix(float damping, float gain)
{
    return damping * (gain - 1.0f);
}

/* A is the square root of the linear gain (10^(dB/40)). Frequency and Q may be fixed or
 * supplied by the controls. A changes the poles as well as the output mix. */
static inline __attribute__((always_inline)) float frost_eq_bell_damping(float inverse_q, float A)
{
    return inverse_q / A;
}

static inline __attribute__((always_inline)) float frost_eq_integrator(float g, float damping)
{
    return 1.0f / (1.0f + g * (g + damping));
}

typedef struct {
    float g;
    float a;
    float m0;
    float m1;
    float m2;
} FrostEqCoefficients;

static inline __attribute__((always_inline)) FrostEqCoefficients
frost_eq_prepare(float g, float inverse_q, float A, float rootA, unsigned shape)
{
    FrostEqCoefficients c = {g, 0.0f, 1.0f, 0.0f, 0.0f};
    float k = inverse_q;
    if (shape == 0u) {
        k = frost_eq_bell_damping(k, A);
        c.m1 = frost_eq_bell_mix(k, A * A);
    } else if (shape == 1u) {
        c.g /= rootA;
        c.m1 = k * (A - 1.0f);
        c.m2 = A * A - 1.0f;
    } else {
        c.g *= rootA;
        c.m0 = A * A;
        c.m1 = k * (1.0f - A) * A;
        c.m2 = 1.0f - A * A;
    }
    c.a = frost_eq_integrator(c.g, k);
    return c;
}

/* Shelf slope is the RBJ S control. S = 1 is the steepest monotonic
 * shelf. Newton steps are bounded for the user-facing gain and slope range. */
static inline float frost_eq_shelf_damping(float A, float slope)
{
    const float square = (A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f;
    float k = 0.5f * (4.0f + 0.25f * square);
    for (unsigned i = 0; i < 4u; ++i) {
        k = 0.5f * (k + square / k);
    }
    return k;
}

#endif
