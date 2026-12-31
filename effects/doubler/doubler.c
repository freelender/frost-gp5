#include "doubler.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

#define DB_LEN FROST_DOUBLER_WORDS /* 2,304: not a power of two, wrapped by compare */
#define DB_STEP 24000u             /* a new random target every half second */
#define DB_SCALE 8192.0f           /* int16 store: +/- 4.0 */

void frost_doubler_reset(FrostDoubler *s)
{
    FrostModulation *r = s->ring;
    memset(s, 0, sizeof(*s));
    s->ring = r;
    s->rng = 0x9E3779B9u;
    s->tdl = 0.012f * FROST_FS;
    s->dl = s->tdl;
    s->tg = 1.0f;
    s->g = 1.0f;
    if (r) {
        memset(r->line.pcm, 0, sizeof(r->line.pcm));
        r->valid = 0;
        r->position = 0;
    }
}
static inline __attribute__((always_inline)) unsigned db_xs(unsigned *r)
{
    unsigned x = *r;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *r = x;
    return x;
}
static inline __attribute__((always_inline)) float db_u01(unsigned *r)
{
    return (float)(db_xs(r) >> 8) * (1.0f / 16777216.0f);
}
static inline __attribute__((always_inline)) float db_flush(float v)
{
    return (v < 1e-20f && v > -1e-20f) ? 0.0f : v;
}

FROST_HOT FROST_NOINLINE FROST_OVL(doubler) void frost_doubler_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostDoubler *s = (FrostDoubler *)state;
    int16_t *b = s->ring->line.pcm;
    unsigned i;
    const unsigned st = frost_side_on();
    const float tight = p[0] * 0.01f;
    const float det = p[1] * 0.01f;
    const float m = p[2] * 0.01f;
    const float width = p[3] * 0.01f;
    const float lo = 0.010f * FROST_FS;
    /* 10..16 ms (tight) .. 10..40 ms (loose) */
    const float span = (0.006f + 0.024f * tight) * FROST_FS;
    /* samples a sample: about 1..8 cents */
    const float maxr = 0.0006f + 0.0042f * det;
    const float a_hp = frost_onepole(180.0f);
    const float dry = 1.0f - m;
    const float wet = m;
    /* constant power over MIX (VSQRT, once a block) */
    const float norm = 1.0f / __builtin_sqrtf(dry * dry + wet * wet);
    const float gd = dry * norm;
    const float gw = wet * norm;
    const float side_on = st ? 1.0f : 0.0f;
    const float sw = width * side_on;
    unsigned w = s->w;
    unsigned cnt = s->cnt;
    unsigned r = s->rng;
    float dl = s->dl;
    float rate = s->rate;
    float tdl = s->tdl;
    float g = s->g;
    float tg = s->tg;
    float hp = s->hp;
    float *sd = frost_side;
    unsigned sq = frost_side_pos;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        float xi = x[i];
        float d;
        float f;
        float a;
        float v;
        unsigned k;
        unsigned j0;
        unsigned j1;
        int32_t q;
        if (!cnt) {
            cnt = DB_STEP;
            tdl = lo + span * db_u01(&r);
            tg = frost_exp2((db_u01(&r) - 0.5f) * 0.5f);
        } /* +/- 0.25 octave of level = +/- 1.5 dB */
        --cnt;
        /* glide towards the target delay; the rate itself eases (no step in pitch) */
        {
            float want = frost_clampf((tdl - dl) * (1.0f / 4458.0f), -maxr, maxr);
            rate += 0.000459384333f * (want - rate);
            dl += rate;
        }
        g += 4.59375933e-05f * (tg - g);
        q = (int32_t)(xi * DB_SCALE);
        if (q > 32767) {
            q = 32767;
        } else if (q < -32768) {
            q = -32768;
        }
        b[w] = (int16_t)q;
        k = (unsigned)dl;
        f = dl - (float)k;
        j0 = w >= k ? w - k : w + DB_LEN - k;
        j1 = j0 ? j0 - 1u : DB_LEN - 1u;
        a = (float)b[j0] * (1.0f / DB_SCALE);
        d = a + f * ((float)b[j1] * (1.0f / DB_SCALE) - a);
        hp += a_hp * (d - hp);
        d -= hp; /* wet-only 180 Hz high-pass: no low comb thump in the sum */
        d *= g;
        ++w;
        if (w >= DB_LEN) {
            w = 0;
        }
        v = gd * xi + gw * d;
        y[i] = v;
        if (st) {
            sd[sq & (FROST_SIDE_BLOCK - 1u)] = sw * (gd * xi - gw * d);
            ++sq;
        }
    }
    if (st) {
        frost_side_pos = sq;
        frost_side_used = 1;
    }
    s->w = w;
    s->cnt = cnt;
    s->rng = r;
    s->dl = dl;
    s->rate = rate;
    s->tdl = tdl;
    s->g = g;
    s->tg = tg;
    s->hp = db_flush(hp);
}
FROST_HOT FROST_NOINLINE FROST_OVL(doubler)
float frost_doubler_sample(FrostDoubler *s, float x, const float *p)
{
    float y;
    frost_doubler_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
