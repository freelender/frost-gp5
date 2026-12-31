#include <string.h>
#include "dynamics.h"
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../common/df2t_bell.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
static float time_coef(float ms)
{
    return 1.0f / (1.0f + ms * 0.001f * FROST_FS);
}

/* Dyna Comp-style: OTA gain cell inside a FEEDBACK loop. The detector reads
 * the cell's own output (rectified, fast attack ~2 ms, slow ~0.5 s release),
 * giving the characteristic squash/pump. SENS raises the drive into the cell
 * (more compression); OUTPUT 50 = unity make-up, 100 = +12 dB. INSTR BASS:
 * the detector hears the cell's output above 100 Hz only, attacks in 15 ms
 * instead of 2, and the gain follows a 20 ms average of it, so low notes
 * neither pump nor buzz. */
void frost_dynacomp_reset(FrostDynaComp *s)
{
    s->sm = 0.0f;
    s->sc = 0.0f;
    s->lp = 0.0f;
    s->env = 0.0f;
}
/* 2026-12-24: a block entry, knob values and state in locals for the block; the sample entry is a
 * one-sample block. Same arithmetic per sample as before, so the same samples bit for bit. */
FROST_HOT FROST_NOINLINE FROST_OVL(dynacomp) void frost_dynacomp_block(
    void *state, const float *x, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostDynaComp *s = (FrostDynaComp *)state;
    unsigned i;
    const float sens = p[1] * 0.01f;
    const float level = frost_level(p[0]);
    const unsigned bass = frost_bass_on(p[2]);
    float env = s->env;
    float lp = s->lp;
    float sc = s->sc;
    float sm = s->sm;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        const float xi = x[i];
        float k = 6.0f * env;
        float y;
        float r;
        if (bass) {
            k = 6.0f * sm;
            y = xi * (1.0f + 15.0f * sens * sens) / (1.0f + k * k);
            r = frost_absf(frost_bass_split(&sc, y, frost_onepole(100.0f)));
            env += (r - env) * (r > env ? time_coef(15.0f) : time_coef(500.0f));
            sm += (env - sm) * time_coef(20.0f);
        } else {
            y = xi * (1.0f + 15.0f * sens * sens) / (1.0f + k * k);
            r = frost_absf(y);
            env += (r - env) * (r > env ? time_coef(2.0f) : time_coef(500.0f));
        }
        y = frost_lp(&lp, y, frost_onepole(8000.0f));
        out[i] = frost_rail(0.8f * y * level, 8.0f);
    }
    s->env = env;
    s->lp = lp;
    s->sc = sc;
    s->sm = sm;
}
FROST_HOT FROST_NOINLINE FROST_OVL(dynacomp)
float frost_dynacomp_sample(FrostDynaComp *s, float x, const float *p)
{
    float y;
    frost_dynacomp_block(s, &x, &y, 1u, p, 0);
    return y;
}
/* Compressor Plus-style: feed-forward smooth-knee compressor (SUSTAIN sets
 * threshold and ratio together), parallel BLEND with the dry signal, TONE high
 * shelf at ~2 kHz (+/-9 dB, higher = brighter) and LEVEL make-up. PICKUP
 * selects detector timing: SINGLE 3/250 ms, HUMBKR 8/400 ms with a pad, BASS
 * 20/600 ms without one (a slower attack lets the pluck through and a release
 * longer than a low E's period keeps the gain from following the waveform,
 * which on bass is heard as pumping and a buzzy low end); BASS also keeps the
 * lows under 100 Hz out of the detector, so a low B does not duck the rest. */
void frost_compplus_reset(FrostCompPlus *s)
{
    s->sc = 0.0f;
    s->shelf = 0.0f;
    s->tone = 0.0f;
    s->env = 0.0f;
    s->gain = 1.0f;
    s->n = 0;
}
/* 2026-12-24: a block entry (see DYNACOMP's). */
FROST_HOT FROST_NOINLINE FROST_OVL(compplus) void frost_compplus_block(
    void *state, const float *x, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostCompPlus *s = (FrostCompPlus *)state;
    unsigned i;
    unsigned cnt = s->n;
    const float blend = p[2] * 0.01f;
    const float sus = p[0] * 0.01f;
    const float tone = p[3];
    const float level = frost_level(p[1]);
    const unsigned mode = p[4] > 1.5f   ? 2u /* BASS */
                          : p[4] > 0.5f ? 1u /* HUMBKR */
                                        : 0u;
    const float att = mode == 2u   ? time_coef(20.0f)
                      : mode == 1u ? time_coef(8.0f)
                                   : time_coef(3.0f);
    const float rel = mode == 2u   ? time_coef(600.0f)
                      : mode == 1u ? time_coef(400.0f)
                                   : time_coef(250.0f);
    float env = s->env;
    float tz = s->tone;
    float gain = s->gain;
    float shelf = s->shelf;
    float sc = s->sc;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        const float xi = x[i];
        float c;
        float hi;
        float in = mode == 1u ? 0.7f * xi : xi;
        float r;
        if (mode == 2u) {
            r = frost_absf(frost_bass_split(&sc, in, frost_onepole(100.0f)));
        } else {
            r = frost_absf(in);
        }
        env += (r - env) * (r > env ? att : rel);
        /* Gain computer and shelf factor at a 4-sample control rate. */
        const unsigned tick = cnt++;
        if (!(tick & 3u)) {
            float thr = -12.0f - 30.0f * sus;
            float ratio = 2.0f + 8.0f * sus;
            float over = frost_gain_to_db(env) - thr;
            float gdb;
            if (over <= -3.0f) {
                gdb = 0.0f;
            } else if (over < 3.0f) {
                float q = over + 3.0f;
                gdb = (1.0f / ratio - 1.0f) * q * q * (1.0f / 12.0f);
            } else {
                gdb = (1.0f / ratio - 1.0f) * over;
            }
            gdb += -thr * (1.0f - 1.0f / ratio) * 0.35f;
            gain = frost_db_to_gain(gdb);
            shelf = frost_db_to_gain(18.0f * (tone * 0.01f - 0.5f)) - 1.0f;
        }
        c = in * gain;
        hi = c - frost_lp(&tz, c, frost_onepole(2000.0f));
        c += shelf * hi;
        out[i] = frost_rail(((1.0f - blend) * xi + blend * c) * level, 8.0f);
    }
    s->env = env;
    s->tone = tz;
    s->gain = gain;
    s->shelf = shelf;
    s->sc = sc;
    s->n = cnt;
}
FROST_HOT FROST_NOINLINE FROST_OVL(compplus)
float frost_compplus_sample(FrostCompPlus *s, float x, const float *p)
{
    float y;
    frost_compplus_block(s, &x, &y, 1u, p, 0);
    return y;
}
/* Octave-spaced bells with a high shelf at 16 kHz. */
const float frost_ge9_centres[FROST_GE9_BANDS] = {
    62.5f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f};
static const volatile float ge9_bands[][2] FROST_XRODATA = {{0.004090638251f, 0.9702761557f},
                                                            {0.008181413404f, 0.9703109639f},
                                                            {0.01636392214f, 0.9704502154f},
                                                            {0.03273661041f, 0.9710075206f},
                                                            {0.06554346282f, 0.9732415389f},
                                                            {0.1316524976f, 0.982255052f},
                                                            {0.2679491924f, 1.019593003f},
                                                            {0.5773502692f, 1.192841889f}};
#define FROST_EQ9_SHELF_G 1.732050808f
#define FROST_EQ9_SHELF_INVERSE_Q 1.41421356237f
void frost_ge9_reset(FrostGE9 *s)
{
    memset(s, 0, sizeof(*s));
}

/* Each size uses its existing gain units and coefficient refresh interval. */
static FROST_NOINLINE FROST_OVL(ge9) void ge9_prepare(FrostGE9 *s, const float *gain)
{
    for (unsigned i = 0; i < FROST_GE9_BANDS; ++i) {
        if (s->tick && gain[i] == s->gain[i]) {
            continue;
        }
        s->gain[i] = gain[i];
        s->amplitude[i] = frost_db_to_gain(gain[i] * (i == 8u ? 0.25f : 0.5f));
    }
}

static inline __attribute__((always_inline)) FrostDf2tBell ge9_bell(const FrostGE9 *s,
                                                                    unsigned band)
{
    return frost_df2t_bell_prepare(ge9_bands[band][0], ge9_bands[band][1], s->amplitude[band]);
}

static inline __attribute__((always_inline)) void
ge9_finish(FrostGE9 *s, float *y, unsigned n, const float *p)
{
    const float level = frost_db_to_gain(p[0]);
    const float root = s->amplitude[8];
    const float A = root * root;
    const float k = FROST_EQ9_SHELF_INVERSE_Q;
    const FrostEqCoefficients c = frost_eq_prepare(FROST_EQ9_SHELF_G, k, A, root, 2u);
    const float gg = c.g * c.g;
    const float band = c.a * c.m1 * c.g;
    const float low = c.a * c.m2 * gg;
    const float b0 = low + band;
    const float b1 = 2.0f * low;
    const float b2 = low - band;
    const float a1 = 2.0f * c.a * (gg - 1.0f);
    const float a2 = 1.0f - 2.0f * c.a * c.g * k;
    float z1 = s->s[8][0];
    float z2 = s->s[8][1];
    /* DF2T for the shelf's band-pass and low-pass mix, plus dry gain. */
    for (unsigned i = 0; i < n; ++i) {
        const float x = y[i];
        const float filtered = b0 * x + z1;
        z1 = b1 * x + z2 - a1 * filtered;
        z2 = b2 * x - a2 * filtered;
        y[i] = frost_rail((c.m0 * x + filtered) * level, 12.0f);
    }
    s->s[8][0] = z1;
    s->s[8][1] = z2;
}

static inline __attribute__((always_inline)) void
ge9_process(FrostGE9 *s, const float *x, float *y, unsigned n, const float *p)
{
    unsigned i;
    unsigned f;
    const unsigned bells = 8u;
    if (n == 1u) {
        float in = x[0];
        for (i = 0; i < bells; ++i) {
            const float g = ge9_bands[i][0];
            in = frost_df2t_bell_sample(in, &s->s[i][0], &s->s[i][1], g, ge9_bell(s, i));
        }
        y[0] = in;
        ge9_finish(s, y, n, p);
        return;
    }
    for (f = 0; f < n; ++f) {
        y[f] = x[f];
    }
    /* Keep the intermediate sample in registers across two consecutive bells. */
    for (i = 0; i + 1u < bells; i += 2u) {
        const float g = ge9_bands[i][0];
        const float h = ge9_bands[i + 1u][0];
        const FrostDf2tBell first = ge9_bell(s, i);
        const FrostDf2tBell second = ge9_bell(s, i + 1u);
        float z0 = s->s[i][0];
        float z1 = s->s[i][1];
        float w0 = s->s[i + 1u][0];
        float w1 = s->s[i + 1u][1];
        for (f = 0; f < n; ++f) {
            const float v = frost_df2t_bell_sample(y[f], &z0, &z1, g, first);
            y[f] = frost_df2t_bell_sample(v, &w0, &w1, h, second);
        }
        s->s[i][0] = z0;
        s->s[i][1] = z1;
        s->s[i + 1u][0] = w0;
        s->s[i + 1u][1] = w1;
    }
    for (; i < bells; ++i) {
        const float g = ge9_bands[i][0];
        const FrostDf2tBell bell = ge9_bell(s, i);
        float s0 = s->s[i][0];
        float s1 = s->s[i][1];
        for (f = 0; f < n; ++f) {
            y[f] = frost_df2t_bell_sample(y[f], &s0, &s1, g, bell);
        }
        s->s[i][0] = s0;
        s->s[i][1] = s1;
    }
    ge9_finish(s, y, n, p);
}
FROST_HOT FROST_NOINLINE FROST_OVL(ge9) static void ge9_block(
    FrostGE9 *s, const float *x, float *y, unsigned n, const float *p)
{
    unsigned pos = 0;
    const unsigned period = 64u;
    while (pos < n) {
        const unsigned phase = s->tick & (period - 1u);
        unsigned count = period - phase;
        if (count > n - pos) {
            count = n - pos;
        }
        if (!phase) {
            ge9_prepare(s, p + 1u);
        }
        ge9_process(s, x + pos, y + pos, count, p);
        s->tick += count;
        pos += count;
        if (!(s->tick & 63u)) {
            for (unsigned i = 0; i < FROST_GE9_BANDS; ++i) {
                for (unsigned j = 0; j < 2u; ++j) {
                    if (frost_absf(s->s[i][j]) < 1e-20f) {
                        s->s[i][j] = 0.0f;
                    }
                }
            }
        }
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(ge9) void frost_ge9_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    (void)p_start;
    ge9_block(state, x, y, n, p);
}
FROST_HOT FROST_NOINLINE FROST_OVL(ge9)
float frost_ge9_sample(FrostGE9 *s, float x, const float *p)
{
    float y;
    frost_ge9_block(s, &x, &y, 1u, p, 0);
    return y;
}
/* NS-2-style suppressor with an internal sidechain: the detector reads a
 * 100 Hz high-passed copy of the block input (rumble does not hold it open),
 * fast peak attack / 15 ms detector release, open/close hysteresis (close at
 * 0.6 x threshold), a steep 1:5 downward expansion below the closing point
 * instead of a hard chop, 0.5 ms gain attack and DECAY 5 ms..2 s release.
 * THRESH 0..100 spans -80..-20 dBFS. MODE MUTE: enabling the block silences
 * the output (tuning mute); bypassing it returns the dry signal. */
void frost_ns2_reset(FrostNS2 *s)
{
    s->env = 0.0f;
    s->hp = 0.0f;
    s->gain = 1.0f;
    s->open = 1;
}
/* 2026-12-24: a block entry (see DYNACOMP's); the knob cache is read once a block, as each sample
 * of the block read it. */
FROST_HOT FROST_NOINLINE FROST_OVL(ns2) void frost_ns2_block(
    void *state, const float *x, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostNS2 *s = (FrostNS2 *)state;
    unsigned i;
    unsigned open;
    float hp = s->hp;
    float env;
    float gain;
    float thr;
    float close;
    float rel;
    (void)p_start;
    if (p[2] > 0.5f) { /* MUTE: the detector's high-pass still runs */
        for (i = 0; i < n; ++i) {
            (void)frost_hp(&hp, x[i], frost_onepole(100.0f));
            out[i] = 0.0f;
        }
        s->hp = hp;
        return;
    }
    if (!n) {
        return;
    }
    /* 9-slot work: threshold and release follow THRESH/DECAY only (cached). */
    if (frost_knobs_changed(&s->kc, p, 2u)) {
        s->thr = frost_db_to_gain(-80.0f + 0.6f * p[0]);
        s->close = 0.6f * s->thr;
        s->rel = time_coef(5.0f * frost_exp2(p[1] * 0.0864f));
    }
    env = s->env;
    gain = s->gain;
    open = s->open;
    thr = s->thr;
    close = s->close;
    rel = s->rel;
    for (i = 0; i < n; ++i) {
        const float xi = x[i];
        const float sc = frost_absf(frost_hp(&hp, xi, frost_onepole(100.0f)));
        float target;
        env += (sc - env) * (sc > env ? 0.5f : time_coef(15.0f));
        if (open) {
            if (env < close) {
                open = 0;
            }
        } else if (env > thr) {
            open = 1;
        }
        if (open) {
            target = 1.0f;
        } else {
            float r = env / close;
            r *= r;
            target = r * r;
            if (target > 1.0f) {
                target = 1.0f;
            }
        }
        gain += (target - gain) * (target > gain ? time_coef(0.5f) : rel);
        out[i] = xi * gain;
    }
    s->hp = hp;
    s->env = env;
    s->gain = gain;
    s->open = open;
}
FROST_HOT FROST_NOINLINE FROST_OVL(ns2)
float frost_ns2_sample(FrostNS2 *s, float x, const float *p)
{
    float y;
    if (p[2] > 0.5f) {
        (void)frost_hp(&s->hp, x, frost_onepole(100.0f));
        return 0.0f;
    } /* MUTE runs per sample: no block call */
    frost_ns2_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
