#ifndef FROST_EQ_VIEW_H
#define FROST_EQ_VIEW_H
#include "effects/common/eq_section.h"
#include "engine/graphic_eq.h"
#include "controller_math.h"

typedef struct {
    float hz;
    float g;
    float k;
    float m0;
    float m1;
    float m2;
    unsigned index;
} FrostEqViewBand;
/* Band order and colors match the web graph's --band-color palette. */
static const uint16_t eq_view_colors[] = {
    FROST_RGB565(0x4a, 0xd7, 0xf5),
    FROST_RGB565(0xf0, 0xc7, 0x6a),
    FROST_RGB565(0xa7, 0x8b, 0xfa),
    FROST_RGB565(0x6e, 0xe7, 0xb7),
    FROST_RGB565(0xfc, 0xa5, 0xa5),
    FROST_RGB565(0x93, 0xc5, 0xfd),
    FROST_RGB565(0xf9, 0xa8, 0xd4),
    FROST_RGB565(0xbe, 0xf2, 0x64),
    FROST_RGB565(0xfd, 0xba, 0x74),
};
enum {
    EQ_VIEW_LEFT = 8,
    EQ_VIEW_RIGHT = 151,
    EQ_VIEW_TOP = 12,
    EQ_VIEW_CENTRE = 40,
    EQ_VIEW_HALF_HEIGHT = 28
};

/* exp(x) for |x| <= 3.46, used when preparing bands and scales. Range reduction
 * keeps the polynomial's argument below 0.87 in magnitude. */
static float eq_view_gain(float x)
{
    x *= 0.25f;
    float v =
        1.0f + x * (1.0f + x * (0.5f + x * (0.16666667f + x * (0.04166667f + x * 0.00833333f))));
    v *= v;
    return v * v;
}

static float eq_view_warp(float hz)
{
    const float x = hz * (3.14159265f / 48000.0f);
    const float y = 1.57079633f - x;
    const float x2 = x * x;
    const float y2 = y * y;
    const float sin_x =
        x * (1.0f + x2 * (-0.16666667f +
                          x2 * (0.008333333f + x2 * (-0.0001984127f + x2 * 0.000002755732f))));
    const float sin_y =
        y * (1.0f + y2 * (-0.16666667f +
                          y2 * (0.008333333f + y2 * (-0.0001984127f + y2 * 0.000002755732f))));
    return sin_x / sin_y;
}

static FrostEqViewBand eq_view_band(float hz, float k, float gain, unsigned shape, unsigned index)
{
    const float root = eq_view_gain(gain * 0.00287823137f);
    const float A = root * root;
    const float K = A * A;
    FrostEqViewBand band = {hz, eq_view_warp(hz), k, 1.0f, 0.0f, 0.0f, index};
    if (shape == 0u) {
        band.k /= A;
        band.m1 = band.k * (K - 1.0f);
    } else if (shape == 1u) {
        band.g /= root;
        band.m1 = k * (A - 1.0f);
        band.m2 = K - 1.0f;
    } else {
        band.g *= root;
        band.m0 = K;
        band.m1 = k * (1.0f - A) * A;
        band.m2 = 1.0f - K;
    }
    return band;
}

static float eq_view_band_power(const FrostEqViewBand *b, float w)
{
    const float gg = b->g * b->g;
    const float real = gg - w * w;
    const float imag = b->g * w * b->k;
    const float nr = b->m0 * real + b->m2 * gg;
    const float ni = b->m0 * imag + b->m1 * b->g * w;
    return (nr * nr + ni * ni) / (real * real + imag * imag);
}

/* Power at the half-pixel boundary between adjacent dB rows. Build the
 * thresholds once per draw so band fills need only a binary search. */
static void eq_view_gain_grid(float *grid, unsigned range)
{
    const float half_db = 0.23025851f * (float)range / (2.0f * EQ_VIEW_HALF_HEIGHT);
    const float half_ratio = eq_view_gain(half_db);
    const float up = half_ratio * half_ratio;
    const float down = 1.0f / up;
    float above = half_ratio;
    float below = 1.0f / half_ratio;
    for (unsigned i = 0; i < EQ_VIEW_HALF_HEIGHT; ++i) {
        grid[EQ_VIEW_HALF_HEIGHT - 1u - i] = above;
        grid[EQ_VIEW_HALF_HEIGHT + i] = below;
        above *= up;
        below *= down;
    }
}

static int eq_view_power_y(float power, const float *grid)
{
    unsigned low = 0;
    unsigned high = 2u * EQ_VIEW_HALF_HEIGHT;
    while (low < high) {
        const unsigned mid = (low + high) / 2u;
        if (power >= grid[mid]) {
            high = mid;
        } else {
            low = mid + 1u;
        }
    }
    return EQ_VIEW_TOP + (int)low;
}

/* Match the web: room for all bands at full gain, plus 6 dB, rounded up
 * to the next 12 dB tick. */
static unsigned eq_view_peq_range(unsigned count, unsigned band_limit)
{
    return (count * band_limit + 6u + 11u) / 12u * 12u;
}

static int eq_view_x(float hz, float first_hz, float last_hz)
{
    const float position =
        frost_controller_log2(hz / first_hz) / frost_controller_log2(last_hz / first_hz);
    return EQ_VIEW_LEFT + (int)(position * (float)(EQ_VIEW_RIGHT - EQ_VIEW_LEFT) + 0.5f);
}

/* Fade out by three octaves on either side, using the web graph's stops. */
static unsigned eq_view_alpha(float hz, float centre, unsigned selected)
{
    const float ratio = hz > centre ? hz / centre : centre / hz;
    float opacity;
    if (ratio >= 8.0f) {
        return 0;
    }
    if (ratio < 2.82842712f) {
        opacity = 1.0f - 0.27345908f * (ratio - 1.0f);
    } else if (ratio < 4.75682846f) {
        opacity = 0.5f - 0.19705442f * (ratio - 2.82842712f);
    } else {
        opacity = 0.12f - 0.03700019f * (ratio - 4.75682846f);
    }
    return (unsigned)(opacity * (selected ? 24.0f : 8.0f) + 0.5f);
}

static uint16_t eq_view_panel_word(uint16_t color)
{
#ifdef UI_PANEL
    return (uint16_t)((color >> 8) | (color << 8));
#else
    return color;
#endif
}

static void eq_view_fill(int x, int y, int baseline, uint16_t color, unsigned alpha)
{
    const int top = y < baseline ? y : baseline;
    const int end = y < baseline ? baseline : y;
    const unsigned keep = 32u - alpha;
    const unsigned rb = (color & 0xf81fu) * alpha;
    const unsigned g = (color & 0x07e0u) * alpha;
    uint16_t *p = framebuffer + top * 160 + x;
    for (int row = top; row < end; ++row) {
        const unsigned bg = eq_view_panel_word(*p);
        const unsigned mixed_rb = ((rb + (bg & 0xf81fu) * keep) >> 5) & 0xf81fu;
        const unsigned mixed_g = ((g + (bg & 0x07e0u) * keep) >> 5) & 0x07e0u;
        *p = eq_view_panel_word((uint16_t)(mixed_rb | mixed_g));
        p += 160;
    }
}

static void eq_view_draw(const FrostEqViewBand *bands,
                         unsigned count,
                         float level,
                         unsigned range,
                         float first_hz,
                         float last_hz,
                         float hz,
                         unsigned selected_band,
                         int selected_gain_ddb,
                         const Parameter *p,
                         int value,
                         const char *message)
{
    static const struct {
        unsigned hz;
        const char *label;
    } ticks[] = {
        {20, "20"},
        {50, "50"},
        {100, "100"},
        {250, "250"},
        {1000, "1K"},
        {5000, "5K"},
        {18000, "18K"},
    };
    /* Equal x steps multiply frequency by a constant ratio. */
    const float ratio = eq_view_gain(frost_controller_log2(last_hz / first_hz) * 0.69314718f /
                                     (float)(EQ_VIEW_RIGHT - EQ_VIEW_LEFT));
    /* Off the controller's 4 KB stack; only the main loop draws. */
    static float gain_grid[2u * EQ_VIEW_HALF_HEIGHT];
    static uint8_t combined[EQ_VIEW_RIGHT - EQ_VIEW_LEFT + 1];
    eq_view_gain_grid(gain_grid, range);
    const int baseline = eq_view_power_y(level, gain_grid);
    int centres[9];
    int label_end = 0;
    for (unsigned i = 0; i < count; ++i) {
        centres[i] = eq_view_x(bands[i].hz, first_hz, last_hz);
    }
    char shown[24];
    for (unsigned i = 0; i < sizeof ticks / sizeof ticks[0]; ++i) {
        const float tick_hz = (float)ticks[i].hz;
        if (tick_hz < first_hz || tick_hz > last_hz) {
            continue;
        }
        const int x = eq_view_x(tick_hz, first_hz, last_hz);
        const int width = (int)length(ticks[i].label) * 6;
        int left = x - width / 2;
        if (left < 3) {
            left = 3;
        } else if (left + width > 157) {
            left = 157 - width;
        }
        line(x, 12, x, 69, COLOR(31, 51, 74));
        if (left >= label_end) {
            text(left, 73, ticks[i].label, MUTED);
            label_end = left + width + 3;
        }
    }
    line(EQ_VIEW_LEFT, EQ_VIEW_CENTRE, EQ_VIEW_RIGHT, EQ_VIEW_CENTRE, WIRE);
    float frequency = first_hz;
    for (int x = EQ_VIEW_LEFT; x <= EQ_VIEW_RIGHT; ++x) {
        if (x == EQ_VIEW_RIGHT) {
            frequency = last_hz;
        }
        const float w = eq_view_warp(frequency);
        float total = level;
        int selected_y = baseline;
        unsigned selected_alpha = 0;
        for (unsigned i = 0; i < count; ++i) {
            const FrostEqViewBand *b = bands + i;
            /* Sample the exact centre for each band's fill, even for a narrow bell. */
            const int at_centre = x == centres[i];
            const float f = at_centre ? b->hz : frequency;
            const float power = eq_view_band_power(b, w);
            total *= power;
            const float band_power = at_centre ? eq_view_band_power(b, eq_view_warp(f)) : power;
            const int y = eq_view_power_y(level * band_power, gain_grid);
            if (y != baseline) {
                const unsigned selected = b->index == selected_band;
                const unsigned alpha = eq_view_alpha(f, b->hz, selected);
                if (selected) {
                    selected_y = y;
                    selected_alpha = alpha;
                } else if (alpha) {
                    eq_view_fill(x, y, baseline, eq_view_colors[b->index], alpha);
                }
            }
        }
        /* Keep the selected band's color visible through overlapping fills. */
        if (selected_alpha) {
            eq_view_fill(x, selected_y, baseline, eq_view_colors[selected_band], selected_alpha);
        }
        combined[x - EQ_VIEW_LEFT] = (uint8_t)eq_view_power_y(total, gain_grid);
        frequency *= ratio;
    }
    for (int x = EQ_VIEW_LEFT + 1; x <= EQ_VIEW_RIGHT; ++x) {
        line(x - 1,
             combined[x - EQ_VIEW_LEFT - 1],
             x,
             combined[x - EQ_VIEW_LEFT],
             COLOR(211, 235, 245));
    }
    if (hz) {
        const int x = eq_view_x(hz, first_hz, last_hz);
        /* Like the web node, show the band's gain setting plus the output level. */
        const float node_power = level * eq_view_gain(0.0230258509f * (float)selected_gain_ddb);
        const int y = eq_view_power_y(node_power, gain_grid);
        const uint16_t color = eq_view_panel_word(eq_view_colors[selected_band]);
        rect(x - 2, y - 2, 5, 5, color);
        rect(x - 1, y - 1, 3, 3, BG);
        pixel(x, y, INK);
    }
    eq_formatted(shown, p, value);
    text(4, 3, p->name, INK);
    text(156 - (int)length(shown) * 6, 3, shown, INK);
    if (message) {
        rect(0, 12, (int)length(message) * 6 + 5, 11, BG);
        text(3, 14, message, LIST_ALERT);
    }
}

typedef struct {
    float hz;
    float k;
    unsigned shape;
    const char *label;
} FrostGraphicViewBand;
/* first: the control of the first band; level and instr: those of LEVEL and INSTR. */
typedef struct {
    unsigned type;
    unsigned first;
    unsigned level;
    unsigned instr;
    unsigned count;
    unsigned range;
    const FrostGraphicViewBand *guitar;
    const FrostGraphicViewBand *bass;
} FrostGraphicView;
#define FROST_GRAPHIC_VIEW_BAND(hz, g, k, label) {hz, k, 0u, label},
#define FROST_GRAPHIC_VIEW_BANDS(n, GTR, BASS)                                                     \
    static const FrostGraphicViewBand eq_view_ge##n##_guitar[] = {GTR(FROST_GRAPHIC_VIEW_BAND)};   \
    static const FrostGraphicViewBand eq_view_ge##n##_bass[] = {BASS(FROST_GRAPHIC_VIEW_BAND)};
FROST_GRAPHIC_VIEW_BANDS(3, FROST_GE3_GTR, FROST_GE3_BASS)
FROST_GRAPHIC_VIEW_BANDS(5, FROST_GE5_GTR, FROST_GE5_BASS)
FROST_GRAPHIC_VIEW_BANDS(7, FROST_GE7_GTR, FROST_GE7_BASS)
#undef FROST_GRAPHIC_VIEW_BANDS
#undef FROST_GRAPHIC_VIEW_BAND

static const FrostGraphicView *eq_view_graphic(unsigned type)
{
    static const FrostGraphicViewBand ge9[] = {{62.5f, 0.970276156f, 0, 0},
                                               {125.0f, 0.970310964f, 0, 0},
                                               {250.0f, 0.970450215f, 0, 0},
                                               {500.0f, 0.971007521f, 0, 0},
                                               {1000.0f, 0.973241539f, 0, 0},
                                               {2000.0f, 0.982255052f, 0, 0},
                                               {4000.0f, 1.019593003f, 0, 0},
                                               {8000.0f, 1.192841889f, 0, 0},
                                               {16000.0f, 1.414213562f, 2, 0}};
    static const FrostGraphicViewBand basseq[] = {
#define FROST_BASSEQ_VIEW_BAND(hz, g, k, label)                                                    \
    {hz, k, 3u, 0}, /* 3: a bell whose poles stay the same at every gain */
        FROST_GE7_BASSEQ(FROST_BASSEQ_VIEW_BAND)
#undef FROST_BASSEQ_VIEW_BAND
    };
    static const FrostGraphicView graphics[] = {
        {FROST_EQ, 2, 1, 0, 3, 36, eq_view_ge3_guitar, eq_view_ge3_bass},
        {FROST_GE5, 2, 1, 0, 5, FROST_GE5_RESPONSE_RANGE, eq_view_ge5_guitar, eq_view_ge5_bass},
        {FROST_GE7, 2, 1, 0, 7, FROST_GE7_RESPONSE_RANGE, eq_view_ge7_guitar, eq_view_ge7_bass},
        {FROST_GE9, 1, 0, 0, 9, 48, ge9, 0},
        {FROST_BASSEQ, 1, 0, 0, 7, 60, basseq, 0} /* its close mids add up to 55 dB with LEVEL */,
    };
    for (unsigned j = 0; j < sizeof graphics / sizeof graphics[0]; ++j) {
        if (graphics[j].type == type) {
            return &graphics[j];
        }
    }
    return 0;
}

static const FrostGraphicViewBand *eq_view_graphic_bands(const FrostGraphicView *g, unsigned slot)
{
    return g->bass && editor_integer(&editor, slot, g->instr) ? g->bass : g->guitar;
}

/* Match the web's padded bounds. Include both instrument modes so
 * switching GTR/BASS moves the bands without changing the frequency scale. */
static void eq_view_graphic_limits(const FrostGraphicView *g, float *first, float *last)
{
    float low = g->guitar[0].hz;
    float high = g->guitar[g->count - 1u].hz;
    if (g->bass) {
        if (g->bass[0].hz < low) {
            low = g->bass[0].hz;
        }
        if (g->bass[g->count - 1u].hz > high) {
            high = g->bass[g->count - 1u].hz;
        }
    }
    *first = (float)(unsigned)(low / 1.25f + 0.5f);
    if (*first < 20.0f) {
        *first = 20.0f;
    }
    *last = high * 1.25f;
    if (*last > 22000.0f) {
        *last = 22000.0f;
    }
}

static int eq_view_render(
    unsigned type, unsigned slot, unsigned control, const Parameter *desc, const char *message)
{
    FrostEqViewBand bands[9];
    unsigned active = 0;
    unsigned range = 21;
    unsigned selected_band = 9;
    int selected_gain_ddb = 0;
    float level = 1.0f;
    float hz = 0.0f;
    float first_hz = 20.0f;
    float last_hz = 22000.0f;
    const unsigned peq = frost_peq_count(type);
    const unsigned dedicated = type == FROST_LH_SHELF;
    if (peq || dedicated) {
        const unsigned shelves = peq ? (unsigned)editor_integer(&editor, slot, 0) : 0;
        if (peq && !control) {
            return 0;
        }
        if (peq) {
            range = eq_view_peq_range(peq, 18u);
        }
        for (unsigned i = 0; i < (peq ? peq : 2u); ++i) {
            const unsigned base = 3u * i;
            const int shape_control = editor_integer(&editor, slot, base + 1u);
            const int gain = editor_integer(&editor, slot, base + (peq ? 3u : 2u));
            const unsigned frequency =
                (unsigned)editor_integer(&editor, slot, base + (peq ? 2u : 0u));
            if ((control - (peq ? 1u : 0u)) / 3u == i) {
                hz = (float)frequency;
                selected_band = i;
                selected_gain_ddb = gain;
            }
            if (!gain || (dedicated && !shape_control)) {
                continue;
            }
            const unsigned shape = dedicated                                   ? 1u + i
                                   : !frost_peq_band_is_shelf(shelves, i, peq) ? 0u
                                   : shape_control == 1                        ? 2u
                                                                               : 1u;
            float damping =
                shape ? 1.41421356f : 100.0f / (float)(shape_control < 25 ? 71 : shape_control);
            if (dedicated) {
                damping = frost_eq_shelf_damping(eq_view_gain((float)gain * 0.00575646273f),
                                                 (float)shape_control * 0.1f);
            }
            bands[active++] = eq_view_band((float)frequency, damping, (float)gain, shape, i);
        }
    } else {
        const FrostGraphicView *g = eq_view_graphic(type);
        if (!g || (g->bass && control == g->instr)) {
            return 0;
        }
        const FrostGraphicViewBand *gb = eq_view_graphic_bands(g, slot);
        range = g->range;
        eq_view_graphic_limits(g, &first_hz, &last_hz);
        level = eq_view_gain(0.0230258509f * (float)editor_integer(&editor, slot, g->level));
        for (unsigned i = 0; i < g->count; ++i) {
            const unsigned index = g->first + i;
            const int gain = editor_integer(&editor, slot, index);
            if (control == index) {
                hz = gb[i].hz;
                selected_band = i;
                selected_gain_ddb = gain;
            }
            if (!gain) {
                continue;
            }
            const unsigned fixed_poles = gb[i].shape == 3u;
            const float k =
                fixed_poles ? gb[i].k * eq_view_gain((float)gain * 0.00575646273f) : gb[i].k;
            bands[active++] =
                eq_view_band(gb[i].hz, k, (float)gain, fixed_poles ? 0u : gb[i].shape, i);
        }
    }
    int value = editor_integer(&editor, slot, control);
    if (peq) {
        value = frost_peq_control_value(
            (unsigned)editor_integer(&editor, slot, 0), control, value, peq);
    }
    eq_view_draw(bands,
                 active,
                 level,
                 range,
                 first_hz,
                 last_hz,
                 hz,
                 selected_band,
                 selected_gain_ddb,
                 desc,
                 value,
                 message);
    return 1;
}

static int global_eq_view_render(unsigned row, const char *message)
{
    unsigned band;
    unsigned field;
    unsigned active = 0;
    if (!global_eq_control(row, &band, &field)) {
        return 0;
    }
    FrostEqViewBand bands[3];
    for (unsigned i = 0; i < 3u; ++i) {
        const FrostGlobalEqBand b = globals.eq[i];
        if (b.gain_ddb) {
            bands[active++] =
                eq_view_band((float)b.hz, 100.0f / (float)b.q, (float)b.gain_ddb, b.shape, i);
        }
    }
    const Parameter desc = global_eq_parameter(band, field);
    eq_view_draw(bands,
                 active,
                 1.0f,
                 eq_view_peq_range(3u, 12u),
                 20.0f,
                 22000.0f,
                 (float)globals.eq[band].hz,
                 band,
                 globals.eq[band].gain_ddb,
                 &desc,
                 global_eq_value(band, field),
                 message);
    return 1;
}
#endif
