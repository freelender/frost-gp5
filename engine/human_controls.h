#ifndef FROST_HUMAN_CONTROLS_H
#define FROST_HUMAN_CONTROLS_H
/* Generic pedal UI only. Wire floats, legacy diagnostic integers and preset
 * schemas retain their existing units. Knob numbers are not amplitude percent. */
#define FROST_HUMAN_GAIN                                                                           \
    {                                                                                              \
        {"GAIN", "DB", -240, 240, 5, 0, 10, 0},                                                    \
        {                                                                                          \
            "BRIGHT", "", 0, 1, 1, 0, 1, 0                                                         \
        }                                                                                          \
    }
#define FROST_HUMAN_GATE                                                                           \
    {                                                                                              \
        {                                                                                          \
            "THRESH", "", 0, 100, 1, 50, 1, 0                                                      \
        }                                                                                          \
    }
#define FROST_HUMAN_EQ                                                                             \
    {                                                                                              \
        {"INSTR", "", 0, 1, 1, 0, 1, frost_labels_instr}, {"LEVEL", "DB", -150, 150, 5, 0, 10, 0}, \
            {"125", "DB", -150, 150, 5, 0, 10, 0}, {"1K", "DB", -150, 150, 5, 0, 10, 0},           \
        {                                                                                          \
            "8K", "DB", -150, 150, 5, 0, 10, 0                                                     \
        }                                                                                          \
    }
#define FROST_HUMAN_IR                                                                             \
    {                                                                                              \
        {"VOL", "", 0, 100, 1, 80, 1, 0}, {"LOW CUT", "HZ", 0, 400, 10, 0, 1, 0},                  \
        {                                                                                          \
            "HIGH CUT", "HZ", 1000, 20000, 250, 20000, 1, 0                                        \
        }                                                                                          \
    }
#define FROST_HUMAN_OVERDRIVE                                                                      \
    {                                                                                              \
        {"GAIN", "", 0, 100, 1, 16, 1, 0}, {"TONE", "", 0, 100, 1, 50, 1, 0},                      \
        {                                                                                          \
            "VOL", "", 0, 100, 1, 25, 1, 0                                                         \
        }                                                                                          \
    }
#define FROST_HUMAN_DELAY                                                                          \
    {                                                                                              \
        {"TIME", "MS", 1, 459, 5, 250, 1, 0}, {"REPEAT", "", 0, 100, 1, 37, 1, 0},                 \
        {                                                                                          \
            "MIX", "", 0, 100, 1, 30, 1, 0                                                         \
        }                                                                                          \
    }
#define FROST_HUMAN_CHORUS                                                                         \
    {                                                                                              \
        {"RATE", "HZ", 5, 500, 5, 80, 100, 0}, {"DEPTH", "", 0, 100, 1, 50, 1, 0},                 \
            {"MIX", "", 0, 100, 1, 30, 1, 0},                                                      \
        {                                                                                          \
            "INSTR", "", 0, 1, 1, 0, 1, frost_labels_instr                                         \
        }                                                                                          \
    }
#define FROST_HUMAN_FLANGER                                                                        \
    {                                                                                              \
        {"RATE", "HZ", 5, 500, 5, 30, 100, 0}, {"DEPTH", "", 0, 100, 1, 50, 1, 0},                 \
        {                                                                                          \
            "RESO", "", -100, 100, 1, 56, 1, 0                                                     \
        }                                                                                          \
    }
#define FROST_HUMAN_REVERB                                                                         \
    {                                                                                              \
        {"DECAY", "", 0, 100, 1, 79, 1, 0}, {"TONE", "", 0, 100, 1, 50, 1, 0},                     \
            {"MIX", "", 0, 100, 1, 25, 1, 0},                                                      \
        {                                                                                          \
            "QUALITY", "", 0, 1, 1, 0, 1, frost_labels_reverb_quality                              \
        }                                                                                          \
    }
/* Three-band EQ retains the original preset and wire gain units. Use
 * half-dB anchors on the controller, which has no floating-point libm. */
static const float frost_eq_gain_steps[61] = {
    1.7782794100e-01f, 1.8836490895e-01f, 1.9952623150e-01f, 2.1134890398e-01f, 2.2387211386e-01f,
    2.3713737057e-01f, 2.5118864315e-01f, 2.6607250598e-01f, 2.8183829313e-01f, 2.9853826189e-01f,
    3.1622776602e-01f, 3.3496543916e-01f, 3.5481338923e-01f, 3.7583740429e-01f, 3.9810717055e-01f,
    4.2169650343e-01f, 4.4668359215e-01f, 4.7315125896e-01f, 5.0118723363e-01f, 5.3088444423e-01f,
    5.6234132519e-01f, 5.9566214353e-01f, 6.3095734448e-01f, 6.6834391757e-01f, 7.0794578438e-01f,
    7.4989420933e-01f, 7.9432823472e-01f, 8.4139514165e-01f, 8.9125093813e-01f, 9.4406087629e-01f,
    1.0000000000e+00f, 1.0592537252e+00f, 1.1220184543e+00f, 1.1885022274e+00f, 1.2589254118e+00f,
    1.3335214322e+00f, 1.4125375446e+00f, 1.4962356561e+00f, 1.5848931925e+00f, 1.6788040181e+00f,
    1.7782794100e+00f, 1.8836490895e+00f, 1.9952623150e+00f, 2.1134890398e+00f, 2.2387211386e+00f,
    2.3713737057e+00f, 2.5118864315e+00f, 2.6607250598e+00f, 2.8183829313e+00f, 2.9853826189e+00f,
    3.1622776602e+00f, 3.3496543916e+00f, 3.5481338923e+00f, 3.7583740429e+00f, 3.9810717055e+00f,
    4.2169650343e+00f, 4.4668359215e+00f, 4.7315125896e+00f, 5.0118723363e+00f, 5.3088444423e+00f,
    5.6234132519e+00f};
static inline float frost_eq_knob_gain(int knob)
{
    unsigned offset = (unsigned)(knob + 150);
    unsigned i = offset / 5u;
    float a = frost_eq_gain_steps[i];
    return i == 60u ? a : a + (frost_eq_gain_steps[i + 1] - a) * ((float)(offset % 5u) * 0.2f);
}
static inline int frost_eq_gain_knob(float gain)
{
    unsigned low = 0;
    unsigned high = 60;
    if (!(gain > frost_eq_gain_steps[0])) {
        return -150;
    }
    if (gain >= frost_eq_gain_steps[60]) {
        return 150;
    }
    while (high - low > 1u) {
        unsigned mid = (low + high) / 2u;
        if (gain < frost_eq_gain_steps[mid]) {
            high = mid;
        } else {
            low = mid;
        }
    }
    float a = frost_eq_gain_steps[low];
    float b = frost_eq_gain_steps[high];
    return (int)(5.0f * (float)low + 5.0f * (gain - a) / (b - a) + 0.5f) - 150;
}
/* Threshold = 10^(-5 + 4 * knob/100). 0..100 spans -100..-20 dBFS
 * amplitude; one knob step is 0.8 dB. Constant data avoids controller libm. */
static const float frost_gate_knob[101] = {
    1.000000000e-5f, 1.096478196e-5f, 1.202264435e-5f, 1.318256739e-5f, 1.445439771e-5f,
    1.584893192e-5f, 1.737800829e-5f, 1.905460718e-5f, 2.089296131e-5f, 2.290867653e-5f,
    2.511886432e-5f, 2.754228703e-5f, 3.019951720e-5f, 3.311311215e-5f, 3.630780548e-5f,
    3.981071706e-5f, 4.365158322e-5f, 4.786300923e-5f, 5.248074602e-5f, 5.754399373e-5f,
    6.309573445e-5f, 6.918309709e-5f, 7.585775750e-5f, 8.317637711e-5f, 9.120108394e-5f,
    1.000000000e-4f, 1.096478196e-4f, 1.202264435e-4f, 1.318256739e-4f, 1.445439771e-4f,
    1.584893192e-4f, 1.737800829e-4f, 1.905460718e-4f, 2.089296131e-4f, 2.290867653e-4f,
    2.511886432e-4f, 2.754228703e-4f, 3.019951720e-4f, 3.311311215e-4f, 3.630780548e-4f,
    3.981071706e-4f, 4.365158322e-4f, 4.786300923e-4f, 5.248074602e-4f, 5.754399373e-4f,
    6.309573445e-4f, 6.918309709e-4f, 7.585775750e-4f, 8.317637711e-4f, 9.120108394e-4f,
    1.000000000e-3f, 1.096478196e-3f, 1.202264435e-3f, 1.318256739e-3f, 1.445439771e-3f,
    1.584893192e-3f, 1.737800829e-3f, 1.905460718e-3f, 2.089296131e-3f, 2.290867653e-3f,
    2.511886432e-3f, 2.754228703e-3f, 3.019951720e-3f, 3.311311215e-3f, 3.630780548e-3f,
    3.981071706e-3f, 4.365158322e-3f, 4.786300923e-3f, 5.248074602e-3f, 5.754399373e-3f,
    6.309573445e-3f, 6.918309709e-3f, 7.585775750e-3f, 8.317637711e-3f, 9.120108394e-3f,
    1.000000000e-2f, 1.096478196e-2f, 1.202264435e-2f, 1.318256739e-2f, 1.445439771e-2f,
    1.584893192e-2f, 1.737800829e-2f, 1.905460718e-2f, 2.089296131e-2f, 2.290867653e-2f,
    2.511886432e-2f, 2.754228703e-2f, 3.019951720e-2f, 3.311311215e-2f, 3.630780548e-2f,
    3.981071706e-2f, 4.365158322e-2f, 4.786300923e-2f, 5.248074602e-2f, 5.754399373e-2f,
    6.309573445e-2f, 6.918309709e-2f, 7.585775750e-2f, 8.317637711e-2f, 9.120108394e-2f,
    1.000000000e-1f};
static inline int frost_human_gate_value(float value)
{
    unsigned lo = 0;
    unsigned hi = 100;
    if (!(value > frost_gate_knob[0])) {
        return 0;
    }
    if (value >= frost_gate_knob[100]) {
        return 100;
    }
    while (hi - lo > 1) {
        unsigned mid = (lo + hi) / 2;
        if (value < frost_gate_knob[mid]) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    return (int)((float)lo +
                 (value - frost_gate_knob[lo]) / (frost_gate_knob[hi] - frost_gate_knob[lo]) +
                 0.5f);
}
#endif
