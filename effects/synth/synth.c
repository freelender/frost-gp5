/* SYNTH: a tracking mono synth for the Frost GP-5, written for this firmware (see synth.h). */
#include "synth.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define SY_TOP 8000.0f  /* no cutoff above this */
#define SY_OCTAVES 5.0f /* ENV 100 */
/* voice level against the guitar envelope (host-calibrated, tests/test_synth.py) */
#define SY_ENVGAIN 0.8f
/* Each wave scaled to the RMS of the saw, so WAVE does not change the level: SQR 1, PULSE (25 %,
 * centred) 0.866, SINE 0.7071, TRI the saw's. */
#define SY_SQR 0.57735f
#define SY_PULSE 0.66667f
/* sine: RMS 0.7071 -> the saw's 0.5774 (TRI's RMS is the saw's already) */
#define SY_SINE 0.81650f
#define SY_TOUCH 4.0f /* an envelope of 0.25 opens the filter all the way (ENV) */

/* 2^x, x in [-20, 20], inline (as STEPS) */
static inline __attribute__((always_inline)) float sy_exp2(float x)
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
static inline __attribute__((always_inline)) float sy_flush(float v)
{
    return (v < 1e-20f && v > -1e-20f) ? 0.0f : v;
}
/* PolyBLEP correction for a step of +1 .. -1 at phase 0; t in [0,1), dt the step the
 * oscillator takes now (gliding or not: a target note's step here made spikes of 100 and more).
 * Divides only at an edge. */
static inline __attribute__((always_inline)) float sy_blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

void frost_synth_reset(FrostSynth *s)
{
    frost_nt_reset(&s->lo);
    frost_nt_reset(&s->hi);
    s->hp = 0.0f;
    s->ff2 = -1.0f;
    s->ff1 = -1.0f;
    s->inc = 1.0f / 435.0f;
    s->phase = 0.0f;
    s->env = 0.0f;
    s->f = 0.0f;
    s->band = 0.0f;
    s->low = 0.0f;
    s->tick = 0;
}

/* One block. Knob-derived values once a call (inline arithmetic, cheap enough to redo on every
 * sample entry call); tracking, oscillator, envelope and filter per sample; the coefficient every 8
 * samples by the state's count. The per-sample entry is a one-sample block, so block == sample. */
FROST_HOT FROST_NOINLINE FROST_OVL(synth) void frost_synth_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostSynth *s = (FrostSynth *)state;
    unsigned i;
    /* SQR SAW PULSE SINE TRI */
    const unsigned wave = p[0] < 0.5f   ? 0u
                          : p[0] < 1.5f ? 1u
                          : p[0] < 2.5f ? 2u
                          : p[0] < 3.5f ? 3u
                                        : 4u;
    /* -2 -1 0 +1 */
    const unsigned oct = p[1] < 0.5f   ? 0u  /* -2 */
                         : p[1] < 1.5f ? 1u  /* -1 */
                         : p[1] < 2.5f ? 2u  /* 0 */
                                       : 3u; /* +1 */
    float mult;
    if (oct == 0u) {
        mult = 0.25f;
    } else if (oct == 1u) {
        mult = 0.5f;
    } else if (oct == 2u) {
        mult = 1.0f;
    } else {
        mult = 2.0f;
    }
    /* 100 Hz .. 8 kHz */
    const float base = 100.0f * sy_exp2(frost_clampf(p[2], 0.0f, 100.0f) * 0.0643856f);
    /* damping 1.41 .. 0.062 */
    const float q = 1.4142136f * sy_exp2(frost_clampf(p[3], 0.0f, 100.0f) * -0.045f);
    const float envoct = frost_clampf(p[4], 0.0f, 100.0f) * (SY_OCTAVES / 100.0f);
    const float a_att = 1.0f / (0.002f * FROST_FS);
    /* 20 .. 2000 ms */
    const float a_rel =
        1.0f / (0.02f * sy_exp2(frost_clampf(p[5], 0.0f, 100.0f) * 0.0664386f) * FROST_FS);
    /* 0 .. 300 ms, in samples */
    const float gl = 0.003f * FROST_FS * frost_clampf(p[6], 0.0f, 100.0f);
    /* never over 1: a knob on its way to 0 passes tiny values, and the slide ran away */
    const float a_gl = gl <= 1.0f ? 1.0f : 1.0f / gl;
    /* tamed resonance, as STEPS */
    const float gain = q >= 0.7071068f ? 1.0f : q * 1.4142136f;
    const float mix = frost_clampf(p[7], 0.0f, 100.0f) * 0.01f;
    const float level = frost_clampf(p[8], 0.0f, 100.0f) * 0.02f;
    const float a_hp = 0.00326181807f; /* frost_onepole(25 Hz) */
    float hp = s->hp;
    float ff1 = s->ff1;
    float ff2 = s->ff2;
    float inc = s->inc;
    float phase = s->phase;
    float env = s->env;
    float low = s->low;
    float band = s->band;
    float f = s->f;
    unsigned tick = s->tick;
    (void)p_start;
    for (i = 0; i < n; ++i) {
        const float xi = x[i];
        const float ax = xi < 0.0f ? -xi : xi;
        float d;
        float h;
        float v;
        float dt;
        float t;
        float wet;
        float target;
        unsigned hi;
        /* tracking (effects/common/note_track.h) */
        hp += a_hp * (xi - hp);
        d = xi - hp;
        if (FROST_NT_LOW(&s->lo, d)) {
            ff1 = -ff1;
            if (ff1 > 0.0f) {
                ff2 = -ff2;
            }
        }
        (void)FROST_NT_HIGH(&s->hi, d);
        hi = frost_nt_use_high(&s->lo, &s->hi);
        {
            const FrostNoteTrack *tr = hi ? &s->hi : &s->lo;
            target = tr->target;
        }
        /* oscillator */
        inc += a_gl * (target - inc);
        dt = inc * mult;
        if (dt > 0.45f) {
            dt = 0.45f;
        }
        phase += dt;
        if (phase >= 1.0f) {
            phase -= 1.0f;
        }
        {
            if (wave == 0u && oct != 3u && !hi) {
                float square;
                if (oct == 2u) {
                    square = s->lo.sq;
                } else if (oct == 1u) {
                    square = ff1;
                } else {
                    square = ff2;
                }
                v = SY_SQR * square;
            } else if (wave == 1u) {
                v = 2.0f * phase - 1.0f;
                v -= sy_blep(phase, dt);
            } else if (wave == 0u) {
                v = phase < 0.5f ? 1.0f : -1.0f;
                v += sy_blep(phase, dt);
                t = phase + 0.5f;
                if (t >= 1.0f) {
                    t -= 1.0f;
                }
                v -= sy_blep(t, dt);
                v *= SY_SQR;
            } else if (wave == 2u) {
                v = phase < 0.25f ? 1.0f : -1.0f;
                v += sy_blep(phase, dt);
                t = phase + 0.75f;
                if (t >= 1.0f) {
                    t -= 1.0f;
                }
                v -= sy_blep(t, dt);
                v = SY_PULSE * (v + 0.5f);
            } else if (wave == 3u) { /* sine: a parabola per half cycle, then one correction step
                                        (about 0.1 %), no libm */
                t = 1.0f - 2.0f * phase;
                v = 4.0f * t * (1.0f - __builtin_fabsf(t));
                v = SY_SINE * (v + 0.225f * (v * __builtin_fabsf(v) - v));
            } else {
                /* triangle: no step, so no PolyBLEP */
                v = 1.0f - 4.0f * __builtin_fabsf(phase - 0.5f);
            }
        }
        /* envelope, filter */
        const float env_coeff = ax > env ? a_att : a_rel;
        env += env_coeff * (ax - env);
        if (!(tick & 7u)) {
            float o = env * SY_TOUCH;
            if (o > 1.0f) {
                o = 1.0f;
            }
            {
                float fc = base * sy_exp2(envoct * o);
                if (fc > SY_TOP) {
                    fc = SY_TOP;
                }
                f = 2.0f * frost_sin01_inl(fc * (0.5f / (2.0f * FROST_FS)));
            }
        }
        v *= env * SY_ENVGAIN;
        low += f * band;
        h = v - low - q * band;
        band += f * h;
        low += f * band;
        h = v - low - q * band;
        band += f * h;
        wet = gain * low;
        y[i] = level * (xi + mix * (wet - xi));
        ++tick;
        if (!(tick & 63u)) {
            hp = sy_flush(hp);
            frost_nt_flush_all(&s->lo);
            frost_nt_flush_all(&s->hi);
            env = sy_flush(env);
            low = sy_flush(low);
            band = sy_flush(band);
        }
    }
    s->hp = hp;
    s->ff1 = ff1;
    s->ff2 = ff2;
    s->inc = inc;
    s->phase = phase;
    s->env = env;
    s->low = low;
    s->band = band;
    s->f = f;
    s->tick = tick;
}
FROST_HOT FROST_NOINLINE FROST_OVL(synth)
float frost_synth_sample(FrostSynth *s, float x, const float *p)
{
    float y;
    frost_synth_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
