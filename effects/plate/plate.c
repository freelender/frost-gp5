/* PLATE: the synthesis.guru plate reverb (Shay Shezifi, MIT) for the Frost GP-5 (see plate.h). */
#include "plate.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../reverb/reverb16.h"
#include "../../engine/stereo.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

/* Lengths in core samples (24,000 Hz): Dattorro's lengths at 29,761 Hz x 24,000 / 29,761 x 0.74. */
#define PL_ID1 85u /* input diffusers */
#define PL_ID2 64u
#define PL_ID3 226u
#define PL_ID4 165u
#define PL_A1 401u /* branch A: modulated allpass, delay, allpass, delay */
#define PL_AD1 2657u
#define PL_A2 1074u
#define PL_AD2 2220u
#define PL_B1 542u /* branch B */
#define PL_BD1 2517u
#define PL_B2 1585u
#define PL_BD2 1888u
#define PL_MODA 12.0f /* LFO depth at MOD 25: 0.5 ms (A), 0.58 ms (B); MOD 100 is 4 x */
#define PL_MODB 14.0f
#define PL_MODMAX 56u /* 4 x the deeper one */
#define PL_PRE 4800u  /* PREDELAY up to 200 ms */
/* One window, one pointer: a word written at step t sits at (base - t), and d steps later it is
 * read at (base + d - t), all modulo FROST_PLATE_WORDS. Each line reserves its longest read plus
 * two words. */
#define PB_PRE 0u
#define PB_I1 (PB_PRE + PL_PRE + 2u)
#define PB_I2 (PB_I1 + PL_ID1 + 2u)
#define PB_I3 (PB_I2 + PL_ID2 + 2u)
#define PB_I4 (PB_I3 + PL_ID3 + 2u)
#define PB_A1 (PB_I4 + PL_ID4 + 2u)
#define PB_AD1 (PB_A1 + PL_A1 + PL_MODMAX + 2u)
#define PB_A2 (PB_AD1 + PL_AD1 + 2u)
#define PB_AD2 (PB_A2 + PL_A2 + 2u)
#define PB_B1 (PB_AD2 + PL_AD2 + 2u)
#define PB_BD1 (PB_B1 + PL_B1 + PL_MODMAX + 2u)
#define PB_B2 (PB_BD1 + PL_BD1 + 2u)
#define PB_BD2 (PB_B2 + PL_B2 + 2u)
#define PB_END (PB_BD2 + PL_BD2 + 2u)
#define PL_N FROST_PLATE_WORDS
typedef char PlTankFits[(PB_END <= PL_N && (PL_N & 63u) == 0u) ? 1 : -1]; /* 64 | N: the flush stays
                                                                             on t's 64-step grid */
#define PL_CLEAR 1024u   /* output samples to clear the window in after a reset */
#define PL_CLEAR_STEP 9u /* 32-bit words a sample: 9 x 1,024 x 2 = the window */
typedef char PlClearCovers[(PL_CLEAR * PL_CLEAR_STEP * 2u == PL_N) ? 1 : -1];
/* Output taps (Dattorro's, scaled like the lines), as constants in the code (no table). */
#define PL_TA0 159u
#define PL_TA1 1775u
#define PL_TA2 1142u
#define PL_TA3 1191u
#define PL_TA4 1188u
#define PL_TA5 112u
#define PL_TA6 636u
#define PL_TB0 211u
#define PL_TB1 2164u
#define PL_TB2 733u
#define PL_TB3 1595u
#define PL_TB4 1260u
#define PL_TB5 200u
#define PL_TB6 72u
typedef char
    PlTapsFit[(PL_TA1 <= PL_AD1 && PL_TA2 <= PL_B2 && PL_TA3 <= PL_BD2 && PL_TA4 <= PL_BD1 &&
               PL_TA5 <= PL_A2 && PL_TA6 <= PL_AD2 && PL_TB1 <= PL_BD1 && PL_TB2 <= PL_A2 &&
               PL_TB3 <= PL_AD2 && PL_TB4 <= PL_AD1 && PL_TB5 <= PL_B2 && PL_TB6 <= PL_BD2)
                  ? 1
                  : -1];
#define PL_KH 0.0385088402f   /* 1 - e^(-2 pi 150 / 24,000): input high-pass */
#define PL_KL 0.7299091619f   /* 1 - e^(-2 pi 5,000 / 24,000): input low-pass */
#define PL_KPRE 0.000832986f  /* PREDELAY glide: 50 ms */
#define PL_TONE 0.5665450177f /* 2 pi 1,500 / 24,000 / ln 2: TONE damping 1.5 .. 6 kHz */
#define PL_LFOA (0.55f / FROST_HALF_FS)
#define PL_LFOB (0.71f / FROST_HALF_FS)
#define PL_SCALE 0.74f /* the tank's size against the original: the line gain to this power */

#define PL_WORD_MIN 0x3300d959u /* 3e-8: the least size stored, as float bits */
#define PL_WORD_MAX 0x41ffe000u /* 31.984375: the largest half float over FROST_RV16F_SCALE */
#define PL_WET_MAX 8.0f

/* The window starts silent (cleared by the block entry); the LFOs start apart. Cold, at the tail of
 * dsp-data flash (resident DSP flash is nearly full). */
FROST_XCODE_TAIL_APPEND FROST_COLD void frost_plate_reset(FrostPlate *s)
{
    FrostDelay *r = s->ring;
    memset(s, 0, sizeof(*s));
    s->ring = r;
    s->phb = 0.37f;
    if (r) {
        r->valid = 0;
        r->position = 0;
        frost_dr_reset(&r->rate);
    }
}

static inline __attribute__((always_inline)) unsigned pl_at(unsigned base, unsigned d, unsigned t)
{
    unsigned j = base + d + PL_N - t;
    return j >= PL_N ? j - PL_N : j;
}
static inline __attribute__((always_inline)) float
pl_rd(const int16_t *b, unsigned base, unsigned d, unsigned t)
{
    return frost_rv16f_get(b[pl_at(base, d, t)]);
}
/* Store as a half float; under 3e-8 (about -150 dBFS, the half floats' smallest normal) store +0,
 * so a fading tail cannot hang in a rounding loop among the subnormals and silence comes back
 * exactly. Past the half floats' range (+/-31.98) store the rail: an infinity would go round the
 * tank as NaN, and the chain would drop out and restart every effect. One compare covers both. */
static inline __attribute__((always_inline)) void
pl_wr(int16_t *b, unsigned base, unsigned t, float v)
{
    union {
        float f;
        uint32_t u;
    } w;
    uint32_t a;
    w.f = v;
    a = w.u & 0x7fffffffu;
    if (a - PL_WORD_MIN > PL_WORD_MAX - PL_WORD_MIN) {
        w.u = a < PL_WORD_MIN ? 0u : (w.u & 0x80000000u) | PL_WORD_MAX;
    }
    b[pl_at(base, 0u, t)] = frost_rv16f_put(w.f, 0);
}
/* The wet's rail, well inside what the chain takes from a block (FROST_SIGNAL_LIMIT). */
static inline __attribute__((always_inline)) float pl_rail(float v)
{
    return v > PL_WET_MAX ? PL_WET_MAX : v < -PL_WET_MAX ? -PL_WET_MAX : v;
}
/* Read d (fractional) steps back, linear interpolation. */
static inline __attribute__((always_inline)) float
pl_rdf(const int16_t *b, unsigned base, float d, unsigned t)
{
    unsigned i = (unsigned)d;
    float f = d - (float)i;
    float a = pl_rd(b, base, i, t);
    return a + f * (pl_rd(b, base, i + 1u, t) - a);
}
/* Schroeder allpass of delay d: v = x + g r, y = r - g v (r: v of d steps ago). */
static inline __attribute__((always_inline)) float
pl_ap(int16_t *b, unsigned base, unsigned d, unsigned t, float x, float g)
{
    float r = pl_rd(b, base, d, t);
    float v = x + g * r;
    pl_wr(b, base, t, v);
    return r - g * v;
}
static inline __attribute__((always_inline)) float
pl_apm(int16_t *b, unsigned base, float d, unsigned t, float x, float g)
{
    float r = pl_rdf(b, base, d, t);
    float v = x + g * r;
    pl_wr(b, base, t, v);
    return r - g * v;
}
/* A smooth sine of phase 0..1 (parabolic, within 0.1 %). */
static inline __attribute__((always_inline)) float pl_sine(float ph)
{
    float x = 2.0f * ph - 1.0f;
    float y = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
    return -(0.225f * (y * (y < 0.0f ? -y : y) - y) + y);
}
static inline __attribute__((always_inline)) float pl_flush(float v)
{
    return (v < 1e-20f && v > -1e-20f) ? 0.0f : v;
}

FROST_HOT FROST_NOINLINE FROST_OVL(plate) void frost_plate_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostPlate *s = (FrostPlate *)state;
    FrostDelay *m = s->ring;
    int16_t *b;
    unsigned i;
    unsigned k;
    const unsigned st = frost_side_on(); /* stereo output: also write the side (engine/stereo.h) */
    const float mv = frost_clampf(p[3] * 0.01f, 0.0f, 1.0f);
    const float mix = 1.4f * mv;
    float dry;
    (void)p_start;
    /* MIX: dry at unity up to 50, then cos down to exactly 0 at 100 (the original's law; cos by its
     * Taylor series to x^8, within 3e-5, floored at 0) */
    {
        const float u = mv > 0.5f ? (mv - 0.5f) * FROST_PI : 0.0f;
        const float u2 = u * u;
        dry = mv >= 1.0f ? 0.0f
                         : 1.0f - u2 * (0.5f - u2 * (1.0f / 24.0f - u2 * (1.0f / 720.0f -
                                                                          u2 * (1.0f / 40320.0f))));
        if (dry < 0.0f) {
            dry = 0.0f;
        }
    }
    if (!m) {
        for (i = 0; i < n; ++i) {
            y[i] = x[i];
            if (st) {
                frost_side_write(0.0f);
            }
        }
        return;
    }
    b = m->line.pcm;
    if (s->clear < PL_CLEAR) { /* after a reset: clear the window in pieces, dry only (per sample,
                                  so block == sample) */
        uint32_t *w = (uint32_t *)(void *)b;
        unsigned c = PL_CLEAR - s->clear;
        unsigned from;
        unsigned to;
        if (c > n) {
            c = n;
        }
        from = s->clear * PL_CLEAR_STEP;
        to = (s->clear + c) * PL_CLEAR_STEP;
        for (i = from; i < to; ++i) {
            w[i] = 0u;
        }
        s->clear += c;
        for (i = 0; i < c; ++i) {
            y[i] = dry * x[i];
            if (st) {
                frost_side_write(0.0f);
            }
        }
        if (c == n) {
            return;
        }
        x += c;
        y += c;
        n -= c;
    }
    {
        const float dec = frost_clampf(p[0] * 0.01f, 0.0f, 1.0f);
        /* the original's loop gain 0.35 + 0.62 DECAY^0.6, to the power 0.74 for the smaller tank */
        const float g0 = 0.35f + 0.62f * (dec > 0.0f ? frost_exp2(0.6f * frost_log2(dec)) : 0.0f);
        const float g = frost_exp2(PL_SCALE * frost_log2(g0));
        const float kt =
            1.0f - frost_exp2(-PL_TONE * frost_exp2(0.02f * frost_clampf(p[1], 0.0f, 100.0f)));
        const float mm = frost_clampf(p[2], 0.0f, 100.0f) * 0.04f;
        const float da = PL_MODA * mm;
        const float db = PL_MODB * mm;
        const float want = frost_clampf(p[4], 0.0f, 200.0f) * 24.0f;
        FrostDelayRate rt = m->rate;
        unsigned t = s->t;
        float hp = s->hp;
        float lp1 = s->lp1;
        float lp2 = s->lp2;
        float alp = s->alp;
        float blp = s->blp;
        float pha = s->pha;
        float phb = s->phb;
        float pre = s->pre;
        float dx[10];
        float dy[10];
        for (k = 0; k < 10u; ++k) {
            dx[k] = s->dx[k];
            dy[k] = s->dy[k];
        }
        for (i = 0; i < n; ++i) {
            const float xi = x[i];
            float u = 0.0f;
            float mid = 0.0f;
            float side = 0.0f;
            unsigned odd = frost_dr_in(&rt, xi, &u);
            if (odd) {
                float v;
                float fa;
                float fb;
                float a;
                float bb;
                float yl;
                float yr;
                /* PREDELAY: the tap glides to the knob (50 ms); at 0 the input goes straight
                 * through */
                pl_wr(b, PB_PRE, t, u);
                if (pre != want) {
                    pre += (want - pre) * PL_KPRE;
                    if (pre - want < 1e-3f && want - pre < 1e-3f) {
                        pre = want;
                    }
                }
                v = pre > 0.0f ? pl_rdf(b, PB_PRE, pre, t) : u;
                /* the tank's band: no deep lows, no airy highs; then the dispersion chain and four
                 * diffusers */
                hp += (v - hp) * PL_KH;
                v -= hp;
                lp1 += (v - lp1) * PL_KL;
                lp2 += (lp1 - lp2) * PL_KL;
                v = lp2;
                for (k = 0; k < 10u; ++k) {
                    float o = 0.6f * v + dx[k] - 0.6f * dy[k];
                    dx[k] = v;
                    dy[k] = o;
                    v = o;
                }
                v = pl_ap(b, PB_I1, PL_ID1, t, v, 0.75f);
                v = pl_ap(b, PB_I2, PL_ID2, t, v, 0.75f);
                v = pl_ap(b, PB_I3, PL_ID3, t, v, 0.625f);
                v = pl_ap(b, PB_I4, PL_ID4, t, v, 0.625f);
                /* figure of eight: A takes the end of B, B the end of A */
                fa = v + g * pl_rd(b, PB_BD2, PL_BD2, t);
                fb = v + g * pl_rd(b, PB_AD2, PL_AD2, t);
                pha += PL_LFOA;
                if (pha >= 1.0f) {
                    pha -= 1.0f;
                }
                phb += PL_LFOB;
                if (phb >= 1.0f) {
                    phb -= 1.0f;
                }
                a = pl_apm(b, PB_A1, (float)PL_A1 + da * pl_sine(pha), t, fa, 0.7f);
                pl_wr(b, PB_AD1, t, a);
                a = pl_rd(b, PB_AD1, PL_AD1, t);
                alp += (a - alp) * kt;
                a = pl_ap(b, PB_A2, PL_A2, t, alp * g, 0.5f);
                pl_wr(b, PB_AD2, t, a);
                bb = pl_apm(b, PB_B1, (float)PL_B1 + db * pl_sine(phb), t, fb, 0.7f);
                pl_wr(b, PB_BD1, t, bb);
                bb = pl_rd(b, PB_BD1, PL_BD1, t);
                blp += (bb - blp) * kt;
                bb = pl_ap(b, PB_B2, PL_B2, t, blp * g, 0.5f);
                pl_wr(b, PB_BD2, t, bb);
                /* seven taps a side, after this step's writes (tap 0 = this step) */
                yl = pl_rd(b, PB_AD1, PL_TA0, t) + pl_rd(b, PB_AD1, PL_TA1, t) -
                     pl_rd(b, PB_B2, PL_TA2, t) + pl_rd(b, PB_BD2, PL_TA3, t) -
                     pl_rd(b, PB_BD1, PL_TA4, t) - pl_rd(b, PB_A2, PL_TA5, t) -
                     pl_rd(b, PB_AD2, PL_TA6, t);
                yr = pl_rd(b, PB_BD1, PL_TB0, t) + pl_rd(b, PB_BD1, PL_TB1, t) -
                     pl_rd(b, PB_A2, PL_TB2, t) + pl_rd(b, PB_AD2, PL_TB3, t) -
                     pl_rd(b, PB_AD1, PL_TB4, t) - pl_rd(b, PB_B2, PL_TB5, t) -
                     pl_rd(b, PB_BD2, PL_TB6, t);
                /* 0.35 x (l +/- r) / 2: left + right is twice the mono output */
                mid = pl_rail(0.175f * (yl + yr));
                side = pl_rail(0.175f * (yl - yr));
                if (++t == PL_N) {
                    t = 0u;
                }
                if (!(t & 63u)) {
                    hp = pl_flush(hp);
                    lp1 = pl_flush(lp1);
                    lp2 = pl_flush(lp2);
                    alp = pl_flush(alp);
                    blp = pl_flush(blp);
                    for (k = 0; k < 10u; ++k) {
                        dx[k] = pl_flush(dx[k]);
                        dy[k] = pl_flush(dy[k]);
                    }
                }
            }
            y[i] = dry * xi + mix * frost_dr_out(rt.a, mid, odd);
            if (st) {
                frost_side_write(mix * frost_dr_out(rt.b, side, odd));
            }
        }
        m->rate = rt;
        s->t = t;
        s->hp = hp;
        s->lp1 = lp1;
        s->lp2 = lp2;
        s->alp = alp;
        s->blp = blp;
        s->pha = pha;
        s->phb = phb;
        s->pre = pre;
        for (k = 0; k < 10u; ++k) {
            s->dx[k] = dx[k];
            s->dy[k] = dy[k];
        }
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(plate)
float frost_plate_sample(FrostPlate *s, float x, const float *p)
{
    float y;
    frost_plate_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
