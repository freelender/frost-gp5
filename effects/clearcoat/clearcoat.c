/* CLEARCOAT: port of Airwindows ClearCoat (Chris Johnson) to the GP-5.
 * Original code: Copyright (c) 2011 Airwindows, MIT license (see clearcoat.h
 * and THIRD_PARTY_NOTICES.md). Adapted to float32, one mono network at
 * 48,000 Hz on the shared int16 delay ring, orthogonal (normalized)
 * Householder mixes, and Frost's parameter/TAIL/stereo plumbing. The fpd
 * denormal noise and 32-bit dither are dropped. No sine, no divide in the
 * core loop, no out-of-line calls per sample. */
#include "clearcoat.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

/* The original's room tables (ClearCoatProc.cpp, shortA..shortP per SELECT):
 * each line's delay in samples at 48,000 Hz. Lines A..D are the first group,
 * E..H the second, I..L the third, M..P the last (the left channel's roles). */
static const unsigned short cc_len[FROST_CLEARCOAT_SELECTS][FROST_CLEARCOAT_LINES] FROST_XDATA = {
    {71, 135, 90, 196, 218, 317, 118, 206, 79, 446, 521, 337, 12, 1010, 25, 712},
    {124, 223, 542, 212, 223, 346, 156, 276, 70, 785, 557, 353, 12, 851, 28, 429},
    {128, 296, 318, 158, 218, 262, 222, 549, 54, 738, 461, 448, 12, 1223, 51, 834},
    {21, 516, 328, 299, 283, 349, 404, 621, 54, 446, 759, 451, 12, 1073, 51, 568},
    {122, 421, 492, 315, 188, 518, 349, 645, 79, 373, 902, 99, 12, 1148, 47, 938},
    {65, 401, 321, 296, 229, 309, 355, 903, 136, 257, 802, 529, 12, 1282, 82, 982},
    {79, 339, 514, 273, 146, 554, 428, 643, 135, 1165, 370, 571, 12, 1488, 82, 888},
    {173, 564, 559, 180, 299, 538, 322, 726, 82, 1198, 126, 451, 12, 1373, 86, 1086},
    {45, 807, 298, 64, 333, 361, 317, 835, 46, 959, 1044, 459, 12, 1346, 49, 1043},
    {273, 476, 852, 206, 141, 296, 266, 828, 139, 1295, 348, 534, 12, 1534, 63, 495},
    {344, 555, 1183, 380, 391, 81, 86, 1381, 37, 754, 815, 556, 12, 1906, 101, 439},
    {276, 709, 920, 344, 406, 291, 198, 933, 234, 1671, 1227, 343, 12, 1795, 106, 902},
    {123, 110, 733, 389, 370, 249, 303, 1097, 288, 2057, 169, 291, 12, 2430, 126, 653},
    {237, 1152, 938, 550, 323, 631, 579, 1510, 131, 627, 1534, 515, 12, 2167, 83, 746},
    {85, 827, 1069, 575, 484, 1228, 141, 771, 24, 2334, 385, 1272, 12, 3028, 63, 1649},
    {359, 116, 1208, 404, 675, 156, 1104, 1919, 200, 2251, 1530, 648, 12, 2872, 36, 1735},
    {366, 1807, 420, 678, 754, 1174, 970, 1713, 26, 2875, 1349, 844, 12, 3379, 60, 2575}};
/* Partition: line j owns ring offsets base[j] .. base[j] + its largest delay over
 * all SELECTs (336,1660,1110,623,693,1128,1014,1763,265,2641,1409,1169,11,3104,116,2366);
 * base[16] is the ring size. tests/test_clearcoat.py checks base[j] + len < base[j+1]
 * for every SELECT. */
static const unsigned short cc_base[FROST_CLEARCOAT_LINES + 1u] FROST_XDATA = {0,
                                                                               367,
                                                                               2175,
                                                                               3384,
                                                                               4063,
                                                                               4818,
                                                                               6047,
                                                                               7152,
                                                                               9072,
                                                                               9361,
                                                                               12237,
                                                                               13772,
                                                                               15045,
                                                                               15058,
                                                                               18438,
                                                                               18565,
                                                                               21141};
typedef char CcPartFits[(21141u == FROST_CLEARCOAT_WORDS) ? 1 : -1];
#define CC_N FROST_CLEARCOAT_WORDS

#define CC_CLEAR 1024u
#define CC_CLEAR_STEP 11u /* 32-bit words a sample: 11 x 1,024 covers 21,142 / 2 */
typedef char CcClearCovers[(CC_CLEAR * CC_CLEAR_STEP * 2u >= FROST_CLEARCOAT_WORDS &&
                            CC_N < FROST_DELAY_WORDS)
                               ? 1
                               : -1]; /* CC_N is odd: the last word clears one more */
#define CC_FADE 64u                   /* SELECT change: wet fade-out (samples) before the clear */
/* int16 at +/- 4.0 full scale: the tank runs in these units (+/- 8192 = +/- 1.0) */
#define CC_SCALE 8192.0f
#define CC_UNSCALE (1.0f / 8192.0f)
/* original 1/24 feedback x 16 (four unnormalized mixes, gain 2 each) */
#define CC_FB (2.0f / 3.0f)
/* SubTight input (original subRate at 44.1 kHz; its 0.0625 x 16 fold to 1) */
#define CC_SUB 0.000745005088f
#define CC_SUBP 0.767737114f
#define CC_QUIET 1.0e-20f
/* QUALITY STD: the same network at 24,000 Hz (frost_dr_in / frost_dr_out, as REVERB STD): every
 * delay halves, D = (delay + 1) >> 1 with a minimum of 2 core steps, and one pointer t over a
 * 16,384-word window (as VERBITY2 STD): written at (base - t), read D steps later at (base + D -
 * t). Bases are cumulative (largest D over all SELECTs + 1):
 * 168,830,555,312,347,564,507,882,133,1321,705,585,6,1552,58,1183. */
/* 2026-12-20: the STD window is the 9,728 words the lines need (was a masked 16,384), so a tail
 * delay fits after it (engine/metadata.h FROST_RING_CC_STD). The pointer wraps by compare instead
 * of a mask; the audio is the same. */
#define CC_W FROST_RING_CC_STD
static const unsigned short cc_bstd[FROST_CLEARCOAT_LINES + 1u] FROST_XDATA = {0,
                                                                               184,
                                                                               1089,
                                                                               1694,
                                                                               2034,
                                                                               2412,
                                                                               3027,
                                                                               3580,
                                                                               4541,
                                                                               4686,
                                                                               6125,
                                                                               6893,
                                                                               7530,
                                                                               7537,
                                                                               9228,
                                                                               9292,
                                                                               10581};
typedef char CcStdFits[(10581u <= CC_W && CC_W % 2u == 0u && CC_W <= FROST_CLEARCOAT_WORDS)
                           ? 1
                           : -1]; /* cc_bstd[16]: every D + 1 inside the window and the ring */
/* Ring index base - t (base < CC_W, t < CC_W) on the wrapping window. */
static inline __attribute__((always_inline)) unsigned cc_at(unsigned base, unsigned t)
{
    unsigned k = base + CC_W - t;
    return k >= CC_W ? k - CC_W : k;
}

void frost_clearcoat_reset(FrostClearcoat *s)
{
    FrostDelay *r = s->ring;
    memset(s, 0, sizeof(*s));
    s->ring = r;
    s->sel = 0xFFu;
    if (r) {
        r->valid = 0;
        r->position = 0;
        frost_dr_reset(&r->rate);
    }
}

/* Store: truncated toward zero (the tail ends in exact zero) and saturated; v is already in ring
 * units. */
static inline __attribute__((always_inline)) void cc_wr(int16_t *b, unsigned at, float v)
{
    int32_t q = (int32_t)v;
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
    __asm__("ssat %0, #16, %1" : "=r"(q) : "r"(q));
#else
    if (q > 32767) {
        q = 32767;
    }
    if (q < -32768) {
        q = -32768;
    }
#endif
    b[at] = (int16_t)q;
}
/* HQ line step: write at the position, advance (cycle of delay + 1 words), read back at the new
 * position: the effective delay is exactly the table's sample count. A line here is three ring
 * indices: where it writes next, its end and its start (two loads and one compare a step). */
typedef struct {
    unsigned short at;
    unsigned short end;
    unsigned short start;
} CcLine;
static inline __attribute__((always_inline)) float cc_line(int16_t *b, CcLine *l, float in)
{
    unsigned q = l->at;
    const unsigned end = l->end;
    cc_wr(b, q, in);
    ++q;
    if (q >= end) {
        q = l->start;
    }
    l->at = (unsigned short)q;
    return (float)b[q];
}
#define CC_LN(j, in) cc_line(b, ln + (j), (in))
/* STD line step: one pointer t, written at (base - t), read at (base + D - t). */
#define CC_LS(j, in) (cc_wr(b, cc_at(cc_bstd[j], t), (in)), (float)b[cc_at(rs[j], t)])
/* The small module's STD step (main's, before tail delays): a 16,384-word mask instead of the
 * wrapping window. */
#define CC_SM 0x3FFFu
#define CC_LS_SMALL(j, in) (cc_wr(b, (cc_bstd[j] - t) & CC_SM, (in)), (float)b[(rs[j] - t) & CC_SM])
/* Orthogonal 4x4 Householder: y_i = x_i - 0.5 * sum (the original's 2 x_i - sum, halved). */
#define CC_H4                                                                                      \
    do {                                                                                           \
        float h_ = 0.5f * (a0 + a1 + a2 + a3);                                                     \
        c0 = a0 - h_;                                                                              \
        c1 = a1 - h_;                                                                              \
        c2 = a2 - h_;                                                                              \
        c3 = a3 - h_;                                                                              \
    } while (0)
/* One network step in ring units (input in, line access LN): leaves wet and side, updates fb0..3
 * and pm. */
#define CC_TANK(LN, in)                                                                            \
    do {                                                                                           \
        float a0;                                                                                  \
        float a1;                                                                                  \
        float a2;                                                                                  \
        float a3;                                                                                  \
        float c0;                                                                                  \
        float c1;                                                                                  \
        float c2;                                                                                  \
        float c3;                                                                                  \
        a0 = LN(0, (in) + fb0);                                                                    \
        a1 = LN(1, (in) + fb1);                                                                    \
        a2 = LN(2, (in) + fb2);                                                                    \
        a3 = LN(3, (in) + fb3);                                                                    \
        CC_H4;                                                                                     \
        a0 = LN(4, c0);                                                                            \
        a1 = LN(5, c1);                                                                            \
        a2 = LN(6, c2);                                                                            \
        a3 = LN(7, c3);                                                                            \
        CC_H4;                                                                                     \
        a0 = LN(8, c0);                                                                            \
        a1 = LN(9, c1);                                                                            \
        a2 = LN(10, c2);                                                                           \
        a3 = LN(11, c3);                                                                           \
        CC_H4;                                                                                     \
        a0 = LN(12, c0);                                                                           \
        a1 = LN(13, c1);                                                                           \
        a2 = LN(14, c2);                                                                           \
        a3 = LN(15, c3);                                                                           \
        {                                                                                          \
            float mm = 0.75f * a0 + 0.25f * pm;                                                    \
            pm = a0;                                                                               \
            a0 = mm;                                                                               \
        } /* the original's mulch on M */                                                          \
        {                                                                                          \
            float h = 0.5f * (a0 + a1 + a2 + a3);                                                  \
            fb0 = CC_FB * (a0 - h);                                                                \
            fb1 = CC_FB * (a1 - h);                                                                \
            fb2 = CC_FB * (a2 - h);                                                                \
            fb3 = CC_FB * (a3 - h);                                                                \
            wet = h + h;                                                                           \
        }                                                                                          \
        side = (a0 - a1) + (a2 - a3);                                                              \
    } while (0)

/* 2026-12-24 (round 4): two passes over at most 64 samples, as the amp heads. The first runs the
 * network (HQ at 48,000 Hz, or STD's half-rate in, network and out) and leaves the wet sum in y[]
 * and the side in frost_side[], both in ring units; the second runs the clamp, SubTight, the SELECT
 * / QUALITY fade and MIX for both qualities. Each loop keeps its own states in registers; every
 * value goes through the same operations in the same order as the one-pass loop, so the output is
 * the same bit for bit (tests/test_clearcoat.py). A pass stops where a fade ends, so the clear
 * starts on the same sample as before. y must not be x (the engine's settled loops and the sample
 * entry pass their own y). small: the pedal's small module (main's STD step and clear,
 * effects/delay/delay.h FROST_RING_PARTS); 0: the ring part. */
static inline __attribute__((always_inline)) void
cc_block(void *state, const float *x, float *y, unsigned n, const float *p, const unsigned small)
{
    FrostClearcoat *s = (FrostClearcoat *)state;
    FrostDelay *m = s->ring;
    int16_t *b = m->line.pcm;
    unsigned i = 0;
    const unsigned st = frost_side_on(); /* stereo output: also write the side (engine/stereo.h) */
    const float mix = p[1] * 0.01f;
    const unsigned hq = p[3] > 0.5f; /* QUALITY: 0 STD (24,000 Hz core), 1 HQ (48,000 Hz) */
    unsigned want = (unsigned)(p[0] + 0.5f);
    float *const sd = frost_side;
    if (want > FROST_CLEARCOAT_SELECTS - 1u) {
        want = FROST_CLEARCOAT_SELECTS - 1u;
    }
    while (i < n) {
        if (s->clear < CC_CLEAR) {
            /* Reset, SELECT or QUALITY change: clear the ring in pieces, dry only meanwhile. */
            uint32_t *w = (uint32_t *)(void *)b;
            unsigned k = n - i;
            unsigned from;
            unsigned to;
            unsigned j;
            if (!s->clear) {
                s->pm = 0.0f;
                s->fade = 0;
                s->t = 0;
                frost_dr_reset(&m->rate);
                for (j = 0; j < 3u; ++j) {
                    s->sh[j] = 0.0f;
                }
                for (j = 0; j < 4u; ++j) {
                    s->fb[j] = 0.0f;
                    s->st[j] = 0.0f;
                }
                for (j = 0; j < 16u; ++j) {
                    s->pos[j] = 0;
                }
            }
            s->sel = (unsigned char)want;
            s->hq = (unsigned char)hq;
            if (k > CC_CLEAR - s->clear) {
                k = CC_CLEAR - s->clear;
            }
            from = s->clear * CC_CLEAR_STEP;
            to = (s->clear + k) * CC_CLEAR_STEP;
            {
                const unsigned most = small || s->hq ? (CC_N + 1u) / 2u : CC_W / 2u;
                if (to > most) {
                    to = most;
                }
            } /* ring part, STD: its window only (a tail delay may follow) */
            for (j = from; j < to; ++j) {
                w[j] = 0u;
            }
            s->clear += k;
            for (j = 0; j < k; ++j) {
                y[i] = x[i] - mix * x[i];
                if (st) {
                    frost_side_write(0.0f);
                }
                ++i;
            }
            continue;
        }
        if ((want != s->sel || hq != s->hq) && !s->fade) {
            s->fade = (unsigned char)CC_FADE;
        }
        {
            const unsigned short *L = cc_len[s->sel];
            unsigned j;
            unsigned c = n - i;
            unsigned k;
            unsigned fade = s->fade;
            unsigned sq = frost_side_pos;
            const unsigned fade0 = fade;
            float fb0 = s->fb[0];
            float fb1 = s->fb[1];
            float fb2 = s->fb[2];
            float fb3 = s->fb[3];
            float pm = s->pm;
            if (c > FROST_SIDE_BLOCK) {
                c = FROST_SIDE_BLOCK;
            }
            if (fade && c > fade) {
                c = fade;
            }
            if (s->hq) {
                CcLine ln[16];
                for (j = 0; j < 16u; ++j) {
                    unsigned at = s->pos[j];
                    if (at > L[j]) {
                        at = 0;
                    }
                    ln[j].start = cc_base[j];
                    ln[j].at = (unsigned short)(cc_base[j] + at);
                    ln[j].end = (unsigned short)(cc_base[j] + L[j] + 1u);
                }
                for (k = 0; k < c; ++k) {
                    float wet;
                    float side;
                    CC_TANK(CC_LN, x[i + k] * CC_SCALE);
                    y[i + k] = wet;
                    if (st) {
                        sd[(sq + k) & (FROST_SIDE_BLOCK - 1u)] = side;
                    }
                }
                for (j = 0; j < 16u; ++j) {
                    s->pos[j] = (unsigned short)(ln[j].at - cc_base[j]);
                }
            } else {
                unsigned rs[16];
                unsigned t = s->t;
                FrostDelayRate rt = m->rate;
                float sh0 = s->sh[0];
                float sh1 = s->sh[1];
                float sh2 = s->sh[2];
                for (j = 0; j < 16u; ++j) {
                    unsigned d = ((unsigned)L[j] + 1u) >> 1;
                    if (d < 2u) {
                        d = 2u;
                    }
                    rs[j] = cc_bstd[j] + d;
                }
                for (k = 0; k < c; ++k) {
                    float wet = 0.0f;
                    float side = 0.0f;
                    float u = 0.0f;
                    float hs[3];
                    unsigned odd = frost_dr_in(&rt, x[i + k], &u);
                    if (odd) {
                        float in = u * CC_SCALE;
                        if (small) {
                            CC_TANK(CC_LS_SMALL, in);
                            ++t;
                        } else {
                            CC_TANK(CC_LS, in);
                            ++t;
                            if (t == CC_W) {
                                t = 0;
                            }
                        }
                    }
                    hs[0] = sh0;
                    hs[1] = sh1;
                    hs[2] = sh2;
                    wet = frost_dr_out(rt.a, wet, odd);
                    if (st) {
                        side = frost_dr_out(hs, side, odd);
                        sh0 = hs[0];
                        sh1 = hs[1];
                        sh2 = hs[2];
                        sd[(sq + k) & (FROST_SIDE_BLOCK - 1u)] = side;
                    }
                    y[i + k] = wet;
                }
                s->t = t;
                m->rate = rt;
                s->sh[0] = sh0;
                s->sh[1] = sh1;
                s->sh[2] = sh2;
            }
            s->fb[0] = fb0;
            s->fb[1] = fb1;
            s->fb[2] = fb2;
            s->fb[3] = fb3;
            s->pm = pm;
            {
                float s0 = s->st[0];
                float s1 = s->st[1];
                float s2 = s->st[2];
                float s3 = s->st[3];
                for (k = 0; k < c; ++k) {
                    float xi = x[i];
                    float wet = y[i] * CC_UNSCALE;
                    float g = 1.0f;
                    if (wet > 1.0f) {
                        wet = 1.0f;
                    }
                    if (wet < -1.0f) {
                        wet = -1.0f;
                    }
                    /* SubTight: subtract the wet low-passed by four one-poles at 0.75 (0.256 at DC)
                     */
                    s0 = CC_SUBP * s0 + CC_SUB * wet;
                    s1 = CC_SUBP * s1 + s0;
                    s2 = CC_SUBP * s2 + s1;
                    s3 = CC_SUBP * s3 + s2;
                    wet -= s3;
                    if (fade) {
                        g = (float)fade * (1.0f / (float)CC_FADE);
                        --fade;
                    }
                    y[i] = xi + mix * (g * wet - xi);
                    if (st) {
                        float *q = sd + (sq & (FROST_SIDE_BLOCK - 1u));
                        *q = mix * g * (*q) * CC_UNSCALE;
                        ++sq;
                    }
                    ++i;
                }
                if (i >= n || (fade0 && !fade)) { /* the end of the call's network run: SubTight
                                                     under 1e-20 to zero, as before */
                    if (s0 < CC_QUIET && s0 > -CC_QUIET) {
                        s0 = 0.0f;
                    }
                    if (s1 < CC_QUIET && s1 > -CC_QUIET) {
                        s1 = 0.0f;
                    }
                    if (s2 < CC_QUIET && s2 > -CC_QUIET) {
                        s2 = 0.0f;
                    }
                    if (s3 < CC_QUIET && s3 > -CC_QUIET) {
                        s3 = 0.0f;
                    }
                }
                s->st[0] = s0;
                s->st[1] = s1;
                s->st[2] = s2;
                s->st[3] = s3;
            }
            if (st) {
                frost_side_pos = sq;
                frost_side_used = 1;
            }
            s->fade = (unsigned char)fade;
            if (fade0 && !fade) {
                s->clear = 0; /* faded out: clear for the new SELECT / QUALITY */
            }
        }
    }
}
/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the ring part
 * (module clearcoat_ring) is loaded only while a tail delay shares the ring with an owner; the
 * small module clearcoat runs main's STD step and clear (its own ring to itself). Host builds have
 * only the ring part (tests/test_ring_parts.py compares the two). 2026-12-24: both come from
 * cc_block, so the small module no longer keeps main's text; its size is in
 * tools/overlay_bytes_48k.json. */
#if FROST_RING_PARTS
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat_ring) void frost_clearcoat_ring_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    (void)p_start;
    cc_block(state, x, y, n, p, 0u);
}
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat_ring)
float frost_clearcoat_ring_sample(FrostClearcoat *s, float x, const float *p)
{
    float y;
    frost_clearcoat_ring_block(s, &x, &y, 1u, p, 0);
    return y;
}
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat) void frost_clearcoat_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    (void)p_start;
    cc_block(state, x, y, n, p, 1u);
}
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat)
float frost_clearcoat_sample(FrostClearcoat *s, float x, const float *p)
{
    float y;
    frost_clearcoat_block(s, &x, &y, 1u, p, 0);
    return y;
}
#else
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat) void frost_clearcoat_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    (void)p_start;
    cc_block(state, x, y, n, p, 0u);
}
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat)
float frost_clearcoat_sample(FrostClearcoat *s, float x, const float *p)
{
    float y;
    frost_clearcoat_block(s, &x, &y, 1u, p, 0);
    return y;
}
#endif
#include "../../engine/overlay_far_off.h"
