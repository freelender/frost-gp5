/* HARMNY: a diatonic harmonizer for the Frost GP-5, written for this firmware (see harmny.h). */
#include "harmny.h"
#include <stddef.h>
#include "../common/frost_dsp.h"
#include "../common/note_track.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
#define FROST_PS_PREFIX harmny
#define FROST_PS_FN FROST_HOT FROST_NOINLINE FROST_OVL(harmny) static
/* size-optimized (was FROST_PS_SMALL FROST_COLD) */
#define FROST_PS_FN_SMALL FROST_HOT FROST_NOINLINE FROST_OVL_OS(harmny) static
#include "../common/pitch_shift_impl.h"
#undef FROST_PS_PREFIX
#undef FROST_PS_FN
typedef char
    frost_harmny_history_fits[(sizeof(FrostPsHistory) == sizeof(FrostModulation)) ? 1 : -1];
#define HA_DOWN_MIN 64.0f          /* lowering: DROP's band */
#define HA_UP_MIN 32.0f            /* raising: OCTAVE's up voice */
#define HA_HOLD 1197u              /* no splice for 25 ms after a pick attack */
#define HA_FADE 960u               /* samples: dry .. harmony after the first note (20 ms) */
#define HA_LOG2_FS_440 6.76938707f /* log2(48000 / 440) */

/* 2^x, x in [-20, 20], inline (as WHAMMY) */
static inline __attribute__((always_inline)) float ha_exp2(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    int i;
    float fr;
    if (x < -20.0f) {
        x = -20.0f;
    } else if (x > 20.0f) {
        x = 20.0f;
    }
    i = (int)(x + 32.0f) - 32;
    fr = x - (float)i;
    v.u = (uint32_t)(i + 127) << 23;
    return v.f * (1.0f + fr * (0.6960656f + fr * (0.2244002f + fr * 0.0794938f)));
}
/* x > 0, about 0.002 semitone */
static inline __attribute__((always_inline)) float ha_log2(float x)
{
    union {
        float f;
        uint32_t u;
    } v;
    float t;
    int e;
    v.f = x;
    e = (int)((v.u >> 23) & 255u) - 127;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
    t = v.f - 1.0f;
    return (float)e + t * (1.43854537f + t * (-0.67807154f + t * (0.32361048f - t * 0.08427316f)));
}
static inline __attribute__((always_inline)) uint16_t ha_median(uint16_t a, uint16_t b, uint16_t c)
{
    if (a > b) {
        if (b > c) {
            return b;
        }
        return a > c ? c : a;
    }
    if (a > c) {
        return a;
    }
    return b > c ? c : b;
}
/* note_track.h's detector step with 16-bit periods. */
static inline __attribute__((always_inline)) void
ha_step(FrostHarmnyTrack *t, float d, float b0, float a1, float a2, float c0, float c1, float c2)
{
    float hy;
    float mag;
    unsigned n = t->count;
    d = frost_nt_lp(t->z, d, b0, a1, a2);
    d = frost_nt_lp(t->z + 2, d, c0, c1, c2);
    mag = d < 0.0f ? -d : d;
    t->fe += (1.0f / (0.01f * FROST_FS)) * (mag - t->fe);
    ++n;
    hy = FROST_NT_HYST * t->fe + FROST_NT_FLOOR;
    if (t->sq < 0) {
        if (d > hy) {
            t->sq = 1;
            if (n >= FROST_NT_MINPER) {
                const float fr = (d - hy) / (d - t->dl); /* once a period */
                if (n <= FROST_NT_MAXPER) {
                    t->per[0] = t->per[1];
                    t->per[1] = t->per[2];
                    t->per[2] =
                        (uint16_t)(16.0f * ((float)n - fr + (float)t->frac * (1.0f / 65536.0f)) +
                                   0.5f);
                }
                n = 0;
                t->frac = (uint16_t)(fr * 65535.0f);
            }
        }
    } else if (d < -hy) {
        t->sq = -1;
    }
    t->dl = d;
    if (n <= 4u * FROST_NT_MAXPER) {
        t->count = (uint16_t)n;
    } else {
        t->count = (uint16_t)(4u * FROST_NT_MAXPER);
    }
}
static inline __attribute__((always_inline)) void ha_flush(FrostHarmnyTrack *t)
{
    unsigned k;
    for (k = 0; k < 4u; ++k) {
        t->z[k] = frost_nt_flush(t->z[k]);
    }
    t->fe = frost_nt_flush(t->fe);
    t->dl = frost_nt_flush(t->dl);
}
static inline __attribute__((always_inline)) void ha_track_reset(FrostHarmnyTrack *t)
{
    unsigned k;
    for (k = 0; k < 4u; ++k) {
        t->z[k] = 0.0f;
    }
    t->dl = 0.0f;
    t->fe = 0.0f;
    t->per[2] = 0;
    t->per[1] = 0;
    t->per[0] = 0;
    t->frac = 0;
    t->count = 0;
    t->sq = -1;
}
/* Semitones from the note to its harmony: KEY k, scale mask m (bit i: i semitones above KEY), VOICE
 * v. */
static inline __attribute__((always_inline)) int
ha_interval(unsigned note, unsigned k, unsigned m, unsigned v)
{
    int s0;
    int t;
    int steps;
    int n;
    unsigned big;
    if (v == 3u) {
        return 12;
    }
    if (v == 5u) {
        return -12;
    }
    s0 = (int)((note + 12u - k) % 12u);
    while (!((m >> s0) & 1u)) {
        --s0; /* a note outside the scale takes the scale note below it (bit 0 is always set) */
    }
    big = m != 0x295u; /* seven notes; PENTA has five */
    if (v == 0u) {
        steps = 2;
    } else if (v == 1u) {
        steps = big ? 4 : 3;
    } else if (v == 2u) {
        steps = big ? 5 : 4;
    } else {
        steps = -2;
    }
    t = s0;
    if (steps > 0) {
        for (n = 0; n < steps;) {
            ++t;
            if ((m >> (t % 12)) & 1u) {
                ++n;
            }
        }
    } else {
        for (n = 0; n < -steps;) {
            --t;
            if ((m >> ((t + 12) % 12)) & 1u) {
                ++n;
            }
        }
    }
    return t - s0;
}
static inline __attribute__((always_inline)) void ha_config(FrostPsConfig *c,
                                                            float dmin,
                                                            float dmax,
                                                            unsigned jmin,
                                                            unsigned jmax,
                                                            unsigned every,
                                                            unsigned refresh,
                                                            unsigned fade_min,
                                                            unsigned fade_max)
{
    c->ratio = 1.0f;
    c->dmin = dmin;
    c->dmax = dmax;
    c->jmin = jmin;
    c->jmax = jmax;
    c->good = 0.97f;
    c->every = every;
    c->phase = 0u;
    c->refresh = refresh;
    c->fade_min = fade_min;
    c->fade_max = fade_max;
}

/* Cold, at the tail of dsp-data flash: resident DSP flash is nearly full. */
FROST_XCODE_TAIL_APPEND FROST_COLD void frost_harmny_reset(FrostHarmny *s)
{
    if (s->ring) {
        frost_ps_zero(s->ring, sizeof(FrostPsHistory));
    }
    frost_ps_zero(&s->in, sizeof *s - offsetof(FrostHarmny, in));
    s->head.d_old = HA_DOWN_MIN;
    s->head.d = HA_DOWN_MIN;
    s->ratio = 1.0f;
    ha_track_reset(&s->lo);
    ha_track_reset(&s->hi);
}
FROST_HOT FROST_NOINLINE FROST_OVL_OS(harmny) void frost_harmny_block(
    void *state, const float *x, float *y, unsigned count, const float *p, const float *p_start)
{
    FrostHarmny *s = (FrostHarmny *)state;
    FrostPsHistory *h = (FrostPsHistory *)(void *)s->ring;
    FrostPsConfig down;
    FrostPsConfig up;
    unsigned i;
    unsigned key;
    if (p[0] <= 0.0f) {
        key = 0u;
    } else if (p[0] >= 11.0f) {
        key = 11u;
    } else {
        key = (unsigned)(p[0] + 0.5f);
    }
    unsigned scale;
    if (p[1] <= 0.0f) {
        scale = 0u;
    } else if (p[1] >= 4.0f) {
        scale = 4u;
    } else {
        scale = (unsigned)(p[1] + 0.5f);
    }
    unsigned voice;
    if (p[2] <= 0.0f) {
        voice = 0u;
    } else if (p[2] >= 5.0f) {
        voice = 5u;
    } else {
        voice = (unsigned)(p[2] + 0.5f);
    }
    unsigned mask;
    if (scale == 0u) {
        mask = 0xAB5u; /* MAJ */
    } else if (scale == 1u) {
        mask = 0x5ADu; /* MIN */
    } else if (scale == 2u) {
        mask = 0x6ADu; /* DORIAN */
    } else if (scale == 3u) {
        mask = 0x6B5u; /* MIXO */
    } else {
        mask = 0x295u; /* PENTA */
    }
    /* 40 .. 2 ms */
    const float glide =
        1.0f / (0.040f * ha_exp2(frost_clampf(p[3], 0.0f, 100.0f) * -0.0432193f) * FROST_FS);
    const float mix = frost_clampf(p[4], 0.0f, 100.0f) * 0.01f;
    const float level = frost_clampf(p[5], 0.0f, 100.0f) * 0.02f;
    float ratio = s->ratio;
    float hp = s->hp;
    float target;
    unsigned note = s->note;
    unsigned tick = s->tick;
    unsigned fade = s->fade;
    (void)p_start;
    if (!h) {
        for (i = 0; i < count; ++i) {
            y[i] = level * x[i];
        }
        return;
    } /* no workspace: dry */
    ha_config(&down, HA_DOWN_MIN, 1600.0f, 32u, 1400u, 4u, 1u, 128u, 1024u);
    ha_config(&up, HA_UP_MIN, 1650.0f, 64u, 1336u, 2u, 0u, 64u, 256u);
    target = note ? ha_exp2((float)ha_interval(note, key, mask, voice) * (1.0f / 12.0f)) : 1.0f;
    for (i = 0; i < count; ++i) {
        const float in = x[i];
        float v = 0.0f;
        float d;
        float wet;
        const unsigned was = ratio > 1.0f;
        /* tracking */
        hp += 0.00326181807f * (in - hp);
        d = in - hp;
        ha_step(&s->lo,
                d,
                0.000135828398f,
                -1.95685128f,
                0.957394597f,
                0.000137544797f,
                -1.98157908f,
                0.982129258f); /* 180 Hz */
        ha_step(&s->hi,
                d,
                0.00193403935f,
                -1.83636964f,
                0.8441058f,
                0.00202657341f,
                -1.9242307f,
                0.932336991f); /* 700 Hz */
        ++tick;
        if (!(tick & 63u)) { /* the note, every 64 samples */
            const uint16_t ml = ha_median(s->lo.per[0], s->lo.per[1], s->lo.per[2]);
            const uint16_t mh = ha_median(s->hi.per[0], s->hi.per[1], s->hi.per[2]);
            const unsigned high =
                mh && s->lo.fe < FROST_NT_WEAK * s->hi.fe && (float)mh < 16.0f / FROST_NT_SPLIT;
            const uint16_t m = high ? mh : ml;
            if (m) {
                const float midi =
                    69.0f + 12.0f * (HA_LOG2_FS_440 - ha_log2((float)m * (1.0f / 16.0f)));
                const float diff = midi - (float)note;
                if ((!note || diff > 0.6f || diff < -0.6f) && midi >= 24.0f && midi <= 108.0f) {
                    note = (unsigned)(midi + 0.5f);
                    target = ha_exp2((float)ha_interval(note, key, mask, voice) * (1.0f / 12.0f));
                }
            }
            ha_flush(&s->lo);
            ha_flush(&s->hi);
            hp = frost_nt_flush(hp);
            tick = 0u;
        }
        ratio += glide * (target - ratio);
        if (note && fade < HA_FADE) {
            ++fade;
        }
        wet = (float)fade * (1.0f / (float)HA_FADE);
        {
            const unsigned raising = ratio > 1.0f;
            FrostPsConfig *c = raising ? &up : &down;
            if (raising != was) {
                s->head.state = FROST_PS_IDLE;
                s->head.best = 0;
            }
            if (harmny_ps_input(&s->in, h, in, raising, HA_HOLD)) {
                if (raising) {
                    s->head.best = 0;
                } else if (s->head.d > HA_DOWN_MIN + 32.0f) {
                    frost_ps_jump(&s->head, HA_DOWN_MIN, 48u);
                }
            }
            if (wet > 0.0f) {
                c->ratio = ratio;
                if (raising) {
                    c->every = frost_ps_up_every(ratio);
                }
                v = harmny_ps_splice(&s->head, h, c, raising || !h->hold);
            } else {
                frost_ps_splicer_reset(&s->head, HA_DOWN_MIN);
            }
        }
        v = in + wet * (v - in);
        y[i] = level * (in + mix * (v - in));
    }
    if (!(hp > -8.0f && hp < 8.0f)) {
        hp = 0.0f;
    }
    s->ratio = ratio;
    s->fade = (uint16_t)fade;
    s->hp = hp;
    s->note = (uint8_t)note;
    s->tick = (uint8_t)tick;
}
FROST_HOT FROST_NOINLINE FROST_OVL(harmny)
float frost_harmny_sample(FrostHarmny *s, float x, const float *p)
{
    float y;
    frost_harmny_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
