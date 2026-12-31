#ifndef FROST_GRAPHIC_EQ_H
#define FROST_GRAPHIC_EQ_H
#include "metadata.h"
/* Centre Hz, prewarped centre at 48 kHz, inverse Q, and pedal label. */
#define FROST_GE3_GTR(X)                                                                           \
    X(125.0f, 8.1814134038e-03f, 2.2222222222e+00f, "125")                                         \
    X(1000.0f, 6.5543462815e-02f, 2.2222222222e+00f, "1K")                                         \
    X(8000.0f, 5.7735026919e-01f, 2.2222222222e+00f, "8K")
#define FROST_GE3_BASS(X)                                                                          \
    X(62.5f, 4.0906382508e-03f, 2.2222222222e+00f, "62.5")                                         \
    X(500.0f, 3.2736610413e-02f, 2.2222222222e+00f, "500")                                         \
    X(4000.0f, 2.6794919243e-01f, 2.2222222222e+00f, "4K")
#define FROST_GE5_GTR(X)                                                                           \
    X(80.0f, 5.2360356057e-03f, 2.0000000000e+00f, "80")                                           \
    X(240.0f, 1.5709255324e-02f, 2.0000000000e+00f, "240")                                         \
    X(750.0f, 4.9126849769e-02f, 2.0000000000e+00f, "750")                                         \
    X(2200.0f, 1.4499309949e-01f, 2.0000000000e+00f, "2.2K")                                       \
    X(6600.0f, 4.6100631443e-01f, 2.0000000000e+00f, "6.6K")
#define FROST_GE5_BASS(X)                                                                          \
    X(50.0f, 3.2725040295e-03f, 2.0000000000e+00f, "50")                                           \
    X(125.0f, 8.1814134038e-03f, 2.0000000000e+00f, "125")                                         \
    X(400.0f, 2.6185921569e-02f, 2.0000000000e+00f, "400")                                         \
    X(1000.0f, 6.5543462815e-02f, 2.0000000000e+00f, "1K")                                         \
    X(4000.0f, 2.6794919243e-01f, 2.0000000000e+00f, "4K")
#define FROST_GE7_GTR(X)                                                                           \
    X(80.0f, 5.2360356057e-03f, 9.7027958481e-01f, "80")                                           \
    X(170.0f, 1.1126933151e-02f, 9.7037128271e-01f, "170")                                         \
    X(350.0f, 2.2911454176e-02f, 9.7075286957e-01f, "350")                                         \
    X(750.0f, 4.9126849769e-02f, 9.7254932732e-01f, "750")                                         \
    X(1500.0f, 9.8491403357e-02f, 9.7948024674e-01f, "1.5K")                                       \
    X(3200.0f, 2.1255656167e-01f, 1.0132036233e+00f, "3.2K")                                       \
    X(6600.0f, 4.6100631443e-01f, 1.1717866432e+00f, "6.6K")
/* Bass keeps octave-spaced centres from 50 Hz to 3.2 kHz. */
#define FROST_GE7_BASS(X)                                                                          \
    X(50.0f, 3.2725040295e-03f, 9.7026369168e-01f, "50")                                           \
    X(100.0f, 6.5450781520e-03f, 9.7029425570e-01f, "100")                                         \
    X(200.0f, 1.3090717085e-02f, 9.7038337100e-01f, "200")                                         \
    X(400.0f, 2.6185921569e-02f, 9.7073995430e-01f, "400")                                         \
    X(800.0f, 5.2407779283e-02f, 9.7216825090e-01f, "800")                                         \
    X(1600.0f, 1.0510423527e-01f, 9.7791302290e-01f, "1.6K")                                       \
    X(3200.0f, 2.1255656167e-01f, 1.0014090410e+00f, "3.2K")

/* BASSEQ keeps the centres and widths its presets were made with. Its third column is the damping
 * of the poles, which stays the same at every gain: the bell's inverse Q is that times the square
 * root of the gain. */
#define FROST_GE7_BASSEQ(X)                                                                        \
    X(50.0f, 3.2725040295e-03f, 7.0711312229e-01f, "50")                                           \
    X(120.0f, 7.8541431290e-03f, 7.0714313485e-01f, "120")                                         \
    X(400.0f, 2.6185921569e-02f, 4.6645678221e-01f, "400")                                         \
    X(500.0f, 3.2736610413e-02f, 4.6658974486e-01f, "500")                                         \
    X(800.0f, 5.2407779283e-02f, 4.6716653104e-01f, "800")                                         \
    X(4500.0f, 3.0334668361e-01f, 7.6074706798e-01f, "4.5K")                                       \
    X(10000.0f, 7.6732698798e-01f, 1.0330841277e+00f, "10K")

/* ±15 dB LEVEL plus overlapping bells can exceed 42 dB in either direction.
 * Keep the same display headroom on the pedal and in the exported web catalog. */
enum { FROST_GE5_RESPONSE_RANGE = 48u, FROST_GE7_RESPONSE_RANGE = 48u };

/* CALIEQ is EQ-5 with its controls in another order: the output level and INSTR after the band
 * gains. */
static inline unsigned frost_graphic_alias(unsigned type)
{
    return type == FROST_CALI_EQ ? FROST_GE5 : type;
}

/* Presets keep EQ-3, EQ-9 and BASSEQ as Frost 0.5.1 saved them, so either version plays the other's
 * presets: the bands, LEVEL, then INSTR. The controls start with INSTR and LEVEL. This is the place
 * in the record of control p; web/gain_filters.js does the same. */
static inline unsigned frost_graphic_stored(unsigned type, unsigned p)
{
    const unsigned bands = type == FROST_EQ       ? 3u
                           : type == FROST_GE9    ? 9u
                           : type == FROST_BASSEQ ? 7u
                                                  : 0u;
    const unsigned first = type == FROST_EQ ? 2u : 1u;
    if (!bands || p >= bands + first) {
        return p;
    }
    return p < first ? bands + first - 1u - p : p - first;
}

static inline unsigned frost_graphic_alias_values(float *out, const float *in, unsigned count)
{
    const unsigned bands = 5u;
    out[0] = count > bands + 1u ? in[bands + 1u] : 0.0f;
    out[1] = count > bands ? in[bands] : 0.0f;
    for (unsigned i = 0; i < bands; ++i) {
        out[i + 2u] = i < count ? in[i] : 0.0f;
    }
    return bands + 2u;
}
#endif
