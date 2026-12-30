/* Reference copies of the per-sample kernels as they were before their block entries (2026-12-15),
 * from frost-screen-20261214 (858ec28), renamed ref_*. tests/library_host.c runs each new block
 * entry against its reference with random chunks and knob moves: output and state must match bit
 * for bit, so the block entries change cost, not sound. Host test code only. */
#ifndef FROST_BLOCK_REFERENCE_H
#define FROST_BLOCK_REFERENCE_H
#include "../effects/common/frost_dsp.h"
#include "../effects/common/filters.h"
#include "../effects/modulators/modulators.h"
#include "../effects/extras/extras.h"
#include "../effects/ns1x/ns1x.h"
#include "../effects/multiband/multiband.h"
#include "../effects/foxx/foxx.h"
#include "../effects/autowah/autowah.h"
#include "../effects/drives2/drives2.h"
#include "../effects/cali_eq/cali_eq.h"
#include "../effects/common/frost_bass.h"
#include "../engine/metadata.h"
#undef MS /* modulators.c has its own, by sample rate */
#define MS(x) ((x) * 48.0f)
static float ref_phase90_sample(FrostPhase90 *s, float x, const float *p)
{
    float y;
    float c;
    unsigned i;
    /* Break frequency updated at an 8-sample control rate (<= 10 Hz LFO). */
    unsigned tick = s->n++;
    if (!(tick & 7u)) {
        float u = 0.5f + 0.5f * frost_triangle01(s->phase);
        s->c = frost_allpass_coef(180.0f * frost_exp2(3.807f * u));
    }
    c = s->c;
    float feedback_gain = p[1] > 0.5f ? 0.45f : 0.0f;
    y = x + feedback_gain * s->fb;
    for (i = 0; i < 4; ++i) {
        y = frost_allpass1(&s->ap[i], y, c);
    }
    s->fb = frost_rail(y, 4.0f);
    s->phase = frost_phase_advance(s->phase, p[0]);
    return 0.5f * (x + y);
}
static float ref_tr2_sample(FrostTR2 *s, float x, const float *p)
{
    float w = p[1] * 0.01f;
    float v = frost_clampf(frost_triangle01(s->phase) * (1.0f + 30.0f * w * w), -1.0f, 1.0f);
    float target = 1.0f - p[2] * 0.01f * (0.5f - 0.5f * v);
    s->gain += (target - s->gain) * 0.0294386683f;
    s->phase = frost_phase_advance(s->phase, p[0]);
    return x * s->gain;
}
static float ref_ring_tap(const FrostModulation *m, unsigned d)
{
    unsigned i;
    if (d > m->valid || d >= FROST_MOD_SAMPLES) {
        return 0.0f;
    }
    i = m->position >= d ? m->position - d : m->position + FROST_MOD_SAMPLES - d;
    return m->line.samples[i];
}
static float ref_ring_read(FrostModState *s, float desired)
{
    unsigned d;
    float f;
    float a;
    desired = frost_clampf(desired, 1.0f, (float)(FROST_MOD_SAMPLES - 3u));
    if (s->distance == 0.0f) {
        s->distance = desired;
    } else if (desired > s->distance + 0.5f) {
        s->distance += 0.5f;
    } else if (desired < s->distance - 0.5f) {
        s->distance -= 0.5f;
    } else {
        s->distance = desired;
    }
    d = (unsigned)s->distance;
    f = s->distance - (float)d;
    a = ref_ring_tap(s->ring, d);
    return a + f * (ref_ring_tap(s->ring, d + 1u) - a);
}
static void ref_ring_write(FrostModState *s, float v)
{
    FrostModulation *m = s->ring;
    m->line.samples[m->position] = frost_rail(v, 4.0f);
    ++m->position;
    if (m->position == FROST_MOD_SAMPLES) {
        m->position = 0;
    }
    if (m->valid < FROST_MOD_SAMPLES) {
        ++m->valid;
    }
}
static float ref_bbd_filter(FrostModState *s, float v, float hz)
{
    float a = frost_onepole(hz);
    return frost_lp(&s->lp[1], frost_lp(&s->lp[0], v, a), a);
}
static float ref_mistress_sample(FrostModState *s, float x, const float *p)
{
    float range = p[1] * 0.01f;
    float sweep = p[3] > 0.5f ? 1.0f : 0.5f + 0.5f * frost_triangle01(s->phase);
    float wet = ref_bbd_filter(s, ref_ring_read(s, MS(0.35f + 6.5f * range * sweep)), 5500.0f);
    ref_ring_write(s, x + 0.85f * p[2] * 0.01f * wet);
    if (p[3] <= 0.5f) {
        s->phase = frost_phase_advance(s->phase, p[0]);
    }
    return 0.5f * (x + wet);
}
static float ref_m117_sample(FrostModState *s, float x, const float *p)
{
    float d = 0.25f + 5.5f * p[0] * 0.01f + 4.0f * p[1] * 0.01f * frost_triangle01(s->phase);
    float delay_ms = d < 0.1f ? 0.1f : d;
    float wet = ref_bbd_filter(s, ref_ring_read(s, MS(delay_ms)), 9000.0f);
    ref_ring_write(s, x + 0.92f * p[3] * 0.01f * wet);
    s->phase = frost_phase_advance(s->phase, p[2]);
    return 0.5f * (x + wet);
}
static float ref_vb2_sample(FrostModState *s, float x, const float *p)
{
    float wet;
    float depth;
    if (p[FROST_PARAMETERS] > 0.5f) {
        s->rise += 1.0f / (p[2] * 48.0f);
        if (s->rise > 1.0f) {
            s->rise = 1.0f;
        }
    } else {
        s->rise = 0.0f;
    }
    depth = p[1] * 0.01f * s->rise;
    wet = ref_bbd_filter(
        s, ref_ring_read(s, MS(3.0f + 2.5f * depth * frost_sin01(s->phase))), 7500.0f);
    ref_ring_write(s, x);
    s->phase = frost_phase_advance(s->phase, p[0] * (0.3f + 0.7f * s->rise));
    return wet;
}
static float ref_rotary_sample(FrostRotary *s, float x, const float *p)
{
    float fast = 0.0f;
    float depth = p[1] * 0.01f;
    float bal = p[2] * 0.01f; /* + TURBO */
    float lo;
    float hi;
    float sh;
    float sd;
    float d;
    float f;
    float a;
    float b;
    float wh;
    float wd;
    unsigned i;
    unsigned j;
    unsigned k;
    if (p[0] > 1.5f) {
        fast = 1.4f;
    } else if (p[0] > 0.5f) {
        fast = 1.0f;
    }
    s->horn_rate += (0.8f + 6.0f * fast - s->horn_rate) * 3.472875e-05f;
    s->drum_rate += (0.67f + 5.23f * fast - s->drum_rate) * 8.360625e-06f;
    s->horn_phase = frost_phase_advance(s->horn_phase, s->horn_rate);
    s->drum_phase = frost_phase_advance(s->drum_phase, s->drum_rate);
    sh = frost_sin01(s->horn_phase);
    sd = frost_sin01(s->drum_phase);
    lo = frost_lp(&s->split, x, 0.0947930501f); /* frost_onepole(800) */
    hi = x - lo;
    s->line[s->pos] = hi;
    d = 6.53061224f + 5.44217687f * depth * sh; /* 1..11 samples (~0.25 ms swing) */
    i = (unsigned)d;
    f = d - (float)i;
    j = (s->pos + FROST_ROTARY_LINE - i) & (FROST_ROTARY_LINE - 1u);
    k = (j + FROST_ROTARY_LINE - 1u) & (FROST_ROTARY_LINE - 1u);
    a = s->line[j];
    b = s->line[k];
    s->pos = (s->pos + 1u) & (FROST_ROTARY_LINE - 1u);
    hi = (a + f * (b - a)) * (1.0f - 0.45f * depth * (0.5f + 0.5f * sh));
    hi = frost_lp(&s->tone, hi, 0.439900846f); /* frost_onepole(6000): horn top roll-off */
    lo *= 1.0f - 0.30f * depth * (0.5f + 0.5f * sd);
    wh = bal * 2.0f;
    if (wh > 1.0f) {
        wh = 1.0f;
    }
    wd = (1.0f - bal) * 2.0f;
    if (wd > 1.0f) {
        wd = 1.0f;
    }
    return (wd * lo + wh * hi) * frost_level(p[3]);
}
static float ref_ringmod_sample(FrostRingMod *s, float x, const float *p)
{
    float c = frost_sin01(s->phase);
    float m = p[1] * 0.01f;
    s->phase = frost_phase_advance(s->phase, p[0]);
    return x + m * (x * c - x);
}
static float ref_harmtrem_sample(FrostHarmTrem *s, float x, const float *p)
{
    float lfo = frost_sin01(s->phase);
    float dep = p[1] * 0.01f;
    float lo;
    float hi;
    s->phase = frost_phase_advance(s->phase, p[0]);
    s->gl += (1.0f - dep * (0.5f + 0.5f * lfo) - s->gl) * 0.0294386683f;
    s->gh += (1.0f - dep * (0.5f - 0.5f * lfo) - s->gh) * 0.0294386683f;
    lo = frost_lp(
        &s->lo2, frost_lp(&s->lo1, x, 0.0784130429f), 0.0784130429f); /* frost_onepole(650) twice */
    hi = x - lo;
    return (lo * s->gl + hi * s->gh) * 1.25f * frost_level(p[2]);
}
static float ref_swell_sample(FrostSwell *s, float x, const float *p)
{
    float a = frost_absf(x);
    float th = frost_db_to_gain(-30.0f - 0.3f * p[1]);
    float follow = a > s->env ? 0.0204147938f : 0.00034913039f; /* ~1 ms attack, ~60 ms release */
    s->env += (a - s->env) * follow;
    if (s->env < 0.5f * th) {
        s->gain = 0.0f;
    } else if (s->gain < 1.0f) {
        s->gain += 1000.0f / (FROST_FS * p[0]);
        if (s->gain > 1.0f) {
            s->gain = 1.0f;
        }
    }
    return x * s->gain * s->gain * frost_level(p[2]);
}
static float ref_ns1x_sample(FrostNS1X *s, float x, const float *p)
{
    float b[3];
    float y = 0.0f;
    unsigned i;
    unsigned gate = p[3] > 0.5f;
    if (p[3] > 1.5f) {
        return 0.0f;
    }
    unsigned tick = s->n++;
    if (!(tick & 15u)) {
        s->thr = frost_db_to_gain(-90.0f + 0.7f * p[0]);
        s->floor = frost_db_to_gain(-0.8f * p[2]);
        s->release = frost_time_ms(5.0f + 14.95f * p[1]);
    }
    frost_split3(s->split, x, b);
    for (i = 0; i < 3; ++i) {
        float a = frost_absf(b[i]);
        float v;
        float target;
        float follow = a > s->env[i] ? frost_time_ms(0.15f) : frost_time_ms(12.0f);
        s->env[i] += (a - s->env[i]) * follow;
        v = s->env[i] / s->thr;
        if (gate) {
            target = v > 1.0f ? 1.0f : 0.0f;
        } else {
            target = frost_clampf(v * v, 0.0f, 1.0f);
        }
        target = s->floor + (1.0f - s->floor) * target;
        float gain_follow = target > s->gain[i] ? frost_time_ms(0.2f) : s->release;
        s->gain[i] += (target - s->gain[i]) * gain_follow;
        y += b[i] * s->gain[i];
    }
    return y;
}
static float ref_multiband_sample(FrostMultiband *s, float x, const float *p)
{
    float b[3];
    float y = 0.0f;
    unsigned i;
    unsigned update = !(s->n++ & 15u);
    if (update) {
        s->attack = frost_time_ms(p[4]);
        s->release = frost_time_ms(p[5]);
    }
    frost_split3(s->split, x, b);
    for (i = 0; i < 3; ++i) {
        float a = frost_absf(b[i]);
        float follow = a > s->env[i] ? s->attack : s->release;
        s->env[i] += (a - s->env[i]) * follow;
        if (update) {
            float over = frost_gain_to_db(s->env[i]) - p[i];
            float db = over > 0.0f ? over * (1.0f / p[3] - 1.0f) : 0.0f;
            s->target[i] = frost_db_to_gain(db);
        }
        s->gain[i] += (s->target[i] - s->gain[i]) * 0.01f;
        y += b[i] * s->gain[i];
    }
    return (x + (y - x) * p[6] * 0.01f) * frost_level(p[7]);
}
static float ref_foxx_sample(FrostFoxx *s, float x, const float *p)
{
    float y;
    float wet = p[6] * 0.01f;
    unsigned i;
    unsigned stages = p[3] > 0.5f ? 10u : 6u;
    s->phase = frost_phase_advance(s->phase, p[0]);
    unsigned tick = s->n++;
    if (!(tick & 7u)) {
        float sweep =
            p[5] > 0.5f ? p[4] * 0.01f : 0.5f + 0.005f * p[1] * frost_triangle01(s->phase);
        s->coef = frost_allpass_coef(140.0f + 2700.0f * sweep * sweep);
    }
    y = x + 0.006f * p[2] * s->feedback;
    for (i = 0; i < stages; ++i) {
        y = frost_allpass1(s->ap + i, y, s->coef);
    }
    s->feedback = frost_rail(y, 4.0f);
    return x + (0.5f * (x + y) - x) * wet;
}
static float ref_autowah_sample(FrostAutowah *s, float x, const float *p)
{
    float a = frost_absf(x);
    float sweep;
    float y;
    int mode = (int)p[3];
    float follow = a > s->env ? frost_time_ms(2.0f) : frost_time_ms(p[2]);
    s->env += (a - s->env) * follow;
    s->phase = frost_phase_advance(s->phase, p[6]);
    sweep = frost_clampf(s->env * p[0] * 0.15f, 0.0f, 1.0f);
    if (mode == 1) {
        sweep = 1.0f - sweep;
    }
    if (mode == 4) {
        sweep = 0.5f + 0.5f * frost_triangle01(s->phase);
    }
    unsigned tick = s->n++;
    if (!(tick & 7u)) {
        float f;
        if (mode == 3) { /* Public vowel formant targets, A E I O U; no tables in relocated code. */
            int v1 = (int)p[4];
            int v2 = (int)p[5];
            float lo1;
            float lo2;
            float hi1;
            float hi2;
            switch (v1) {
            case 0:
                lo1 = 800.0f;
                hi1 = 1150.0f;
                break;
            case 1:
                lo1 = 500.0f;
                hi1 = 1900.0f;
                break;
            case 2:
                lo1 = 300.0f;
                hi1 = 2300.0f;
                break;
            case 3:
                lo1 = 500.0f;
                hi1 = 900.0f;
                break;
            default:
                lo1 = 350.0f;
                hi1 = 700.0f;
                break;
            }
            switch (v2) {
            case 0:
                lo2 = 800.0f;
                hi2 = 1150.0f;
                break;
            case 1:
                lo2 = 500.0f;
                hi2 = 1900.0f;
                break;
            case 2:
                lo2 = 300.0f;
                hi2 = 2300.0f;
                break;
            case 3:
                lo2 = 500.0f;
                hi2 = 900.0f;
                break;
            default:
                lo2 = 350.0f;
                hi2 = 700.0f;
                break;
            }
            s->g[0] = frost_svf_g(lo1 + sweep * (lo2 - lo1));
            s->g[1] = frost_svf_g(hi1 + sweep * (hi2 - hi1));
            s->damping = 0.18f;
        } else {
            f = 180.0f + 18.0f * p[1] + sweep * 2200.0f;
            s->g[0] = frost_svf_g(f);
            s->damping = mode == 2 ? 0.18f : 0.4f;
        }
    }
    y = frost_svf(s->z, x, s->g[0], s->damping) * s->damping;
    if (mode == 3) {
        y = 0.65f * y + 0.35f * s->damping * frost_svf(s->z + 2, x, s->g[1], s->damping);
    }
    return x + (2.0f * y - x) * p[7] * 0.01f;
}
/* YELLOW (SD1) as it was before its block entry (2026-12-19, integrate/bass-openrig-20261218
 * 940258e), INSTR included: sd1_step per sample inside the bass loop. */
static inline float ref_sd1_step(FrostDrive2 *s, float x, const float *p)
{
    float t = p[0] * 0.01f;
    float rd = 1e6f * t * t;
    float g = (10e3f + rd) * (1.0f / 4.7e3f);
    float fc;
    float v;
    float y;
    float lp;
    float tone = p[1] * 0.01f;
    float out;
    v = frost_hp(&s->z[0], x, frost_onepole(720.0f)) * g;
    fc = 1.0f / (2.0f * FROST_PI * (10e3f + rd) * 51e-12f);
    if (fc > 16000.0f) {
        fc = 16000.0f;
    }
    v = frost_lp(&s->z[1], v, frost_onepole(fc));
    y = v >= 0.0f ? v * (1.0f / 0.45f) : v * (1.0f / 0.9f);
    y = frost_soft_clip_aa(&s->z[2], y);
    float side_gain = y >= 0.0f ? 0.45f : 0.9f;
    y = x + side_gain * y;
    lp = frost_lp(&s->z[4], y, frost_onepole(1000.0f));
    out = lp + (0.1f + 1.2f * tone) * (y - lp);
    out = frost_lp(&s->z[5], out, frost_onepole(8000.0f));
    out = frost_hp(&s->z[6], out, frost_onepole(20.0f));
    return frost_rail(0.85f * out * frost_level(p[2]), 8.0f);
}
static float ref_sd1_sample(FrostDrive2 *s, float x, const float *p)
{
    {
        float y;
        float lg = frost_level(p[2]);
        FROST_BASS_LOOP(frost_bass_on(p[3]),
                        &s->z[14],
                        &s->z[15],
                        &s->z[27],
                        &x,
                        &y,
                        1u,
                        160.0f,
                        20.0f,
                        0.0f,
                        lg,
                        -1.0f,
                        1.0f,
                        ref_sd1_step(s, h_, p));
        return y;
    }
}
/* CALI EQ as it was before its block entry (2026-12-19, 940258e), INSTR included. */
static const float ref_cali_k[5][2] = {{-0.999945169f, 0.987855841f},
                                       {-0.99950656f, 0.964001138f},
                                       {-0.995184727f, 0.891547185f},
                                       {-0.958819735f, 0.709988045f},
                                       {-0.649448048f, 0.289067994f}};
static const float ref_cali_k_bass[5][2] = {{-0.999978582f, 0.992392636f},
                                            {-0.999866138f, 0.981089006f},
                                            {-0.998629535f, 0.940701858f},
                                            {-0.991444861f, 0.857851129f},
                                            {-0.866025404f, 0.520538674f}};
static float ref_cali_eq_sample(FrostCaliEq *s, float x, const float *p)
{
    unsigned i;
    const float(*kt)[2] = frost_bass_on(p[FROST_CALI_EQ_BANDS + 1]) ? ref_cali_k_bass : ref_cali_k;
    for (i = 0; i <= FROST_CALI_EQ_BANDS; ++i) {
        if (p[i] != s->db[i]) {
            s->db[i] = p[i];
            s->k[i] = frost_db_to_gain(p[i]);
        }
    }
    for (i = 0; i < FROST_CALI_EQ_BANDS; ++i) {
        float k1 = kt[i][0];
        float k2 = kt[i][1];
        float v;
        float u;
        float a;
        float K = s->k[i];
        v = x - k2 * s->s[i][1];
        u = v - k1 * s->s[i][0];
        a = k2 * v + s->s[i][1];
        s->s[i][1] = k1 * u + s->s[i][0];
        s->s[i][0] = u;
        x = 0.5f * (1.0f + K) * x + 0.5f * (1.0f - K) * a;
    }
    return frost_rail(x * s->k[FROST_CALI_EQ_BANDS], 12.0f);
}
/* 2026-12-24 efficiency round: verbatim copies of the per-sample kernels that block entries
 * replaced (974a78f): DYNACOMP, COMPPLUS, NS2, TREBLE BOOST, CRUSHER and BASS. */
#include "../effects/dynamics/dynamics.h"
#include "../effects/treble_boost/treble_boost.h"
#include "../effects/bass/bass.h"
static float ref_time_coef(float ms)
{
    return 1.0f / (1.0f + ms * 0.001f * FROST_FS);
}
#define REF_BASS_UNSET (-1000.0f)
#define REF_BASS_RELEASE 0.999586555f /* peak followers: ~50 ms */
#define REF_BASS_FLOOR 0.004f         /* below this input peak (about -48 dBFS) the sub fades out */
#define REF_BASS_ARM                                                                               \
    (-0.25f) /* the fundamental must swing this far below zero before the next cycle counts */
static float ref_dynacomp_sample(FrostDynaComp *s, float x, const float *p)
{
    float sens = p[1] * 0.01f;
    float k = 6.0f * s->env;
    float y;
    float r;
    if (frost_bass_on(p[2])) {
        k = 6.0f * s->sm;
        y = x * (1.0f + 15.0f * sens * sens) / (1.0f + k * k);
        r = frost_absf(frost_bass_split(&s->sc, y, frost_onepole(100.0f)));
        float follow = r > s->env ? ref_time_coef(15.0f) : ref_time_coef(500.0f);
        s->env += (r - s->env) * follow;
        s->sm += (s->env - s->sm) * ref_time_coef(20.0f);
    } else {
        y = x * (1.0f + 15.0f * sens * sens) / (1.0f + k * k);
        r = frost_absf(y);
        float follow = r > s->env ? ref_time_coef(2.0f) : ref_time_coef(500.0f);
        s->env += (r - s->env) * follow;
    }
    y = frost_lp(&s->lp, y, frost_onepole(8000.0f));
    return frost_rail(0.8f * y * frost_level(p[0]), 8.0f);
}

static float ref_compplus_sample(FrostCompPlus *s, float x, const float *p)
{
    float blend = p[2] * 0.01f;
    float c;
    float hi;
    unsigned mode = 0u;
    float in;
    float r;
    float time_ms;
    if (p[4] > 1.5f) {
        mode = 2u;
    } else if (p[4] > 0.5f) {
        mode = 1u;
    }
    in = mode == 1u ? 0.7f * x : x;
    r = mode == 2u ? frost_absf(frost_bass_split(&s->sc, in, frost_onepole(100.0f)))
                   : frost_absf(in);
    if (r > s->env) { /* attack */
        time_ms = 3.0f;
        if (mode == 2u) {
            time_ms = 20.0f;
        } else if (mode == 1u) {
            time_ms = 8.0f;
        }
    } else { /* release */
        time_ms = 250.0f;
        if (mode == 2u) {
            time_ms = 600.0f;
        } else if (mode == 1u) {
            time_ms = 400.0f;
        }
    }
    s->env += (r - s->env) * ref_time_coef(time_ms);
    /* Gain computer and shelf factor at a 4-sample control rate. */
    unsigned tick = s->n++;
    if (!(tick & 3u)) {
        float sus = p[0] * 0.01f;
        float thr = -12.0f - 30.0f * sus;
        float ratio = 2.0f + 8.0f * sus;
        float over = frost_gain_to_db(s->env) - thr;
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
        s->gain = frost_db_to_gain(gdb);
        s->shelf = frost_db_to_gain(18.0f * (p[3] * 0.01f - 0.5f)) - 1.0f;
    }
    c = in * s->gain;
    hi = c - frost_lp(&s->tone, c, frost_onepole(2000.0f));
    c += s->shelf * hi;
    return frost_rail(((1.0f - blend) * x + blend * c) * frost_level(p[1]), 8.0f);
}

static float ref_ns2_sample(FrostNS2 *s, float x, const float *p)
{
    float sc = frost_absf(frost_hp(&s->hp, x, frost_onepole(100.0f)));
    float thr;
    float target;
    float close;
    if (p[2] > 0.5f) {
        return 0.0f;
    }
    /* 9-slot work: threshold and release follow THRESH/DECAY only (cached). */
    if (frost_knobs_changed(&s->kc, p, 2u)) {
        s->thr = frost_db_to_gain(-80.0f + 0.6f * p[0]);
        s->close = 0.6f * s->thr;
        s->rel = ref_time_coef(5.0f * frost_exp2(p[1] * 0.0864f));
    }
    float follow = sc > s->env ? 0.5f : ref_time_coef(15.0f);
    s->env += (sc - s->env) * follow;
    thr = s->thr;
    close = s->close;
    if (s->open) {
        if (s->env < close) {
            s->open = 0;
        }
    } else if (s->env > thr) {
        s->open = 1;
    }
    if (s->open) {
        target = 1.0f;
    } else {
        float r = s->env / close;
        r *= r;
        target = r * r;
        if (target > 1.0f) {
            target = 1.0f;
        }
    }
    float gain_follow = target > s->gain ? ref_time_coef(0.5f) : s->rel;
    s->gain += (target - s->gain) * gain_follow;
    return x * s->gain;
}

static float ref_treble_boost_sample(FrostTrebleBoost *s, float x, const float *p)
{
    float cutoff = 350.0f + 5.5f * p[1];
    float drive = 1.0f + 0.35f * p[0];
    float bias = 0.15f;
    float y;
    y = frost_hp(&s->hp, x, frost_onepole(cutoff));
    y = frost_germanium_clip(drive * y + bias) - frost_germanium_clip(bias);
    y = frost_hp(&s->dc, y, frost_onepole(25.0f));
    y = frost_lp(&s->lp, y, frost_onepole(12000.0f));
    return y * frost_level(p[2]);
}

static float ref_crusher_sample(FrostCrusher *s, float x, const float *p)
{
    s->acc += p[1] * (1000.0f / FROST_FS); /* RATE in kHz */
    if (s->acc >= 1.0f) {
        float q = frost_exp2(p[0] - 1.0f);
        float v = frost_clampf(x, -1.0f, 1.0f) * q;
        int n = (int)(v < 0.0f ? v - 0.5f : v + 0.5f);
        s->held = (float)n / q;
        s->acc -= (float)(int)s->acc;
    }
    return x + p[2] * 0.01f * (s->held - x);
}

static float ref_bass_sample(FrostBass *s, float x, const float *p)
{
    float *z = s->z;
    float h;
    float f;
    float a;
    float u;
    float sub;
    float y;
    float ef;
    float ei;
    const float lp70 = 0.00907978074f;      /* frost_onepole(70 Hz) */
    h = frost_hp(&z[0], x, 0.00520871499f); /* 40 Hz: hum and thumps out of the tracker */
    f = frost_lp(&z[1], h, lp70);
    f = frost_lp(&z[2], f, lp70);
    f = frost_lp(&z[3], f, lp70);
    f = frost_lp(&z[4], f, lp70);
    a = frost_absf(f);
    ef = z[5] * REF_BASS_RELEASE;
    if (a > ef) {
        ef = a;
    }
    z[5] = ef;
    a = frost_absf(h);
    ei = z[6] * REF_BASS_RELEASE;
    if (a > ei) {
        ei = a;
    }
    z[6] = ei;
    /* The fundamental, normalized to about +/-1 whatever the note's level, so
     * the same thresholds work on a soft high note and a hard low one. */
    u = ef > 1e-7f ? f / ef : 0.0f;
    if (u < REF_BASS_ARM) {
        z[8] = 1.0f;
    } else if (z[8] != 0.0f && u >= 0.0f) {
        z[8] = 0.0f;
        z[7] = -z[7];
    } /* upward zero crossing: one more cycle */
    /* Every other cycle inverted: half the frequency, joined at the zero crossings;
     * 0.75 below brings it back to about the input level (Node model, 30/11). */
    sub = z[7] * u * ei;
    float open = ei > REF_BASS_FLOOR ? 1.0f : 0.0f;
    z[9] += 0.00413513204f * (open - z[9]); /* gate, ~5 ms */
    if (p[2] != z[12]) {
        z[12] = p[2];
        z[13] = frost_onepole(frost_taper_log(p[2], 100.0f, 4.32192809f));
    } /* TONE 100 Hz .. 2 kHz */
    sub = frost_lp(&z[10], sub * z[9], z[13]);
    sub = frost_lp(&z[11], sub, z[13]);
    y = 0.75f * p[0] * 0.01f * sub + p[1] * 0.01f * x;
    return frost_rail(y * frost_level(p[3]), 8.0f);
}
#undef MS
#endif
