#ifndef FROST_CONTROLLER_MATH_H
#define FROST_CONTROLLER_MATH_H
#include <stdint.h>

/* log2 for positive normal floats, |error| < 1e-6 (atanh series on the mantissa). */
static inline float frost_controller_log2(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    float m;
    float s;
    float s2;
    float ln;
    int e;
    v.f = x;
    e = (int)((v.u >> 23) & 255u) - 127;
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;
    m = v.f;
    if (m > 1.41421356f) {
        m *= 0.5f;
        ++e;
    }
    s = (m - 1.0f) / (m + 1.0f);
    s2 = s * s;
    ln = 2.0f * s *
         (1.0f + s2 * (1.0f / 3.0f + s2 * (1.0f / 5.0f + s2 * (1.0f / 7.0f + s2 * (1.0f / 9.0f)))));
    return (float)e + ln * 1.44269504f;
}
#endif
