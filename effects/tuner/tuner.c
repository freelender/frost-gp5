#include "tuner.h"
/* The DSP build places two functions outside its resident flash and calls them
 * there (firmware/dsp/firmware.h). */
#ifndef FROST_TUNER_PLACE
#define FROST_TUNER_PLACE
#define FROST_TUNER_FAR(f) f
#endif
/* Keeps the function it stands in at its size on the pedal: later DSP flash code must not move. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_TUNER_PAD(n) __asm__ volatile(".rept " #n "\n\tnop\n\t.endr")
#else
#define FROST_TUNER_PAD(n) (void)0
#endif
/* Cold/flash code: runs only while the tuner is active (the chain is skipped
 * and the output muted then). Bounded work per block, see tuner.h. */
enum { TUNER_IDLE, TUNER_COARSE, TUNER_FINE };
int frost_tuner_start(FrostTuner *t, void *mem, unsigned bytes)
{
    float *f = (float *)mem;
    if (!mem || bytes < FROST_TUNER_BYTES) {
        return 0;
    }
    t->buf[0] = f;
    t->buf[1] = f + FROST_TUNER_N;
    t->c = f + 2u * FROST_TUNER_N;
    t->d = t->c + FROST_TUNER_CN;
    t->fd = t->d + FROST_TUNER_CTAU_MAX + 2u;
    t->fine0 = 0;
    t->odd = 0;
    t->step = 0;
    t->low = 0.0f;
    t->cap = 0;
    t->fill = 0;
    t->phase = TUNER_IDLE;
    t->held = 0.0f;
    t->level = 0.0f;
    t->pair = 0.0f;
    t->lp = 0.0f;
    t->freq = 0.0f;
    t->clarity = 0.0f;
    t->seq = 0;
    t->active = 1;
    return 1;
}
void frost_tuner_stop(FrostTuner *t)
{
    t->active = 0;
    t->phase = TUNER_IDLE;
}
/* External linkage: no static function may land in the DSP's boot-adjacent region. */
void frost_tuner_none(FrostTuner *t);
void frost_tuner_none(FrostTuner *t)
{
    t->freq = 0.0f;
    t->clarity = 0.0f;
    t->phase = TUNER_IDLE;
    ++t->seq;
}
/* Coarse pass done: YIN cumulative mean normalized difference, threshold, parabola. */
void frost_tuner_coarse_pick(FrostTuner *t);
void frost_tuner_coarse_pick(FrostTuner *t)
{
    float *n = t->d;
    float sum = 0.0f;
    float best = 1e30f;
    float den;
    float off;
    float coarse;
    unsigned tau;
    unsigned pick = 0;
    int f0;
    for (tau = 1; tau <= FROST_TUNER_CTAU_MAX + 1u; ++tau) {
        sum += n[tau];
        n[tau] = sum > 0.0f ? n[tau] * (float)tau / sum : 1.0f;
    }
    for (tau = FROST_TUNER_CTAU_MIN; tau <= FROST_TUNER_CTAU_MAX; ++tau) {
        if (n[tau] < 0.2f) {
            while (tau < FROST_TUNER_CTAU_MAX && n[tau + 1] < n[tau]) {
                ++tau;
            }
            pick = tau;
            break;
        }
        if (n[tau] < best) {
            best = n[tau];
            pick = tau;
        }
    }
    if (!pick || n[pick] > 0.5f) {
        frost_tuner_none(t);
        return;
    }
    den = n[pick - 1] - 2.0f * n[pick] + n[pick + 1];
    off = den > 1e-12f ? 0.5f * (n[pick - 1] - n[pick + 1]) / den : 0.0f;
    if (off > 0.5f) {
        off = 0.5f;
    }
    if (off < -0.5f) {
        off = -0.5f;
    }
    coarse = 4.0f * ((float)pick + off);
    t->clarity = 1.0f - n[pick];
    f0 = (int)(coarse + 0.5f) - FROST_TUNER_FINE;
    if (f0 < 1) {
        f0 = 1;
    }
    if (f0 + 2 * FROST_TUNER_FINE + (int)FROST_TUNER_W >= (int)FROST_TUNER_N) {
        f0 = (int)FROST_TUNER_N - (int)FROST_TUNER_W - 2 * FROST_TUNER_FINE - 1;
    }
    t->fine0 = (unsigned)f0;
    t->step = 0;
    t->phase = TUNER_FINE;
    FROST_TUNER_PAD(6);
}
/* A pitch was found. A loud string always counts. A quiet one (a passive pickup, or a note
 * ringing out) counts while it stays on the note it had; a new quiet note must be clearer.
 * Mains hum and its harmonics do not count. A string that fades into the hum reads lower and
 * lower: a lower quiet note needs a new pluck, seen as a rise of the level. */
void frost_tuner_publish(FrostTuner *t, float f);
FROST_TUNER_PLACE void frost_tuner_publish(FrostTuner *t, float f)
{
    float d = f - t->held;
    unsigned same = d < 0.03f * t->held && d > -0.03f * t->held;
    unsigned plucked = f > t->held || t->level > FROST_TUNER_RISE * t->low;
    unsigned hum = 0;
    unsigned ok = t->level > FROST_TUNER_LOUD;
    unsigned mains;
    for (mains = 50; mains <= 60 && f < FROST_TUNER_HUM_MAX; mains += 10) {
        unsigned k = (unsigned)(f / (float)mains + 0.5f);
        float off = f - (float)(k * mains);
        /* faint hum reads less exactly */
        float near = k == 1u || t->level <= FROST_TUNER_QUIET ? 1.5f : 1.0f;
        if (k && off < near && off > -near) {
            hum = 1;
        }
    }
    if (!ok && !hum) {
        if (same) {
            ok = t->clarity >= FROST_TUNER_SAME;
        } else {
            ok = plucked && t->level > FROST_TUNER_QUIET && t->clarity >= FROST_TUNER_CLEAR;
        }
    }
    if (ok) {
        t->held = f;
        t->low = t->level;
        t->freq = f;
    } else {
        t->freq = 0.0f;
        t->clarity = 0.0f;
    }
    t->phase = TUNER_IDLE;
    ++t->seq;
}
/* Fine pass done: minimum of the raw difference, parabola. */
void frost_tuner_fine_pick(FrostTuner *t);
void frost_tuner_fine_pick(FrostTuner *t)
{
    const float *d = t->fd;
    unsigned k;
    unsigned m = 1;
    float den;
    float off;
    for (k = 2; k < 2u * FROST_TUNER_FINE; ++k) {
        if (d[k] < d[m]) {
            m = k;
        }
    }
    den = d[m - 1] - 2.0f * d[m] + d[m + 1];
    off = den > 1e-20f ? 0.5f * (d[m - 1] - d[m + 1]) / den : 0.0f;
    if (off > 0.5f) {
        off = 0.5f;
    }
    if (off < -0.5f) {
        off = -0.5f;
    }
    FROST_TUNER_FAR(frost_tuner_publish)(t, FROST_TUNER_RATE / ((float)(t->fine0 + m) + off));
    FROST_TUNER_PAD(4);
}
/* A reading is due: copy the newest N samples, oldest first (the ring keeps
 * filling meanwhile), and start the coarse pass. */
void frost_tuner_snapshot(FrostTuner *t);
FROST_TUNER_PLACE void frost_tuner_snapshot(FrostTuner *t)
{
    float *b = t->buf[1];
    float e = 0.0f;
    unsigned i = t->cap;
    unsigned k;
    for (k = 0; k < FROST_TUNER_N; ++k) {
        b[k] = t->buf[0][i];
        ++i;
        if (i == FROST_TUNER_N) {
            i = 0;
        }
    }
    for (k = FROST_TUNER_N - FROST_TUNER_W; k < FROST_TUNER_N; ++k) {
        e += b[k] * b[k];
    }
    t->level = e / (float)FROST_TUNER_W;
    t->fill = FROST_TUNER_N - FROST_TUNER_HOP;
    if (t->level < t->low) {
        t->low = t->level;
    }
    if (t->level <= FROST_TUNER_SILENT) {
        t->held = 0.0f;
        t->freq = 0.0f;
        t->clarity = 0.0f;
        ++t->seq;
        return;
    }
    for (k = 0; k < FROST_TUNER_CN; ++k) {
        t->c[k] = 0.25f * (b[4 * k] + b[4 * k + 1] + b[4 * k + 2] + b[4 * k + 3]);
    }
    t->step = 1;
    t->phase = TUNER_COARSE;
}
void frost_tuner_block(FrostTuner *t, const float *x, unsigned n)
{
    unsigned i;
    unsigned k;
    if (!t->active) {
        return;
    }
    /* capture: one-pole low-pass (~3 kHz), average pairs -> 24 kHz */
    for (i = 0; i < n; ++i) {
        t->lp += 0.348f * (x[i] - t->lp);
        if (!t->odd) {
            t->pair = t->lp;
            t->odd = 1;
            continue;
        }
        t->odd = 0;
        t->buf[0][t->cap] = 0.5f * (t->pair + t->lp);
        ++t->cap;
        if (t->cap == FROST_TUNER_N) {
            t->cap = 0;
        }
        if (t->fill < FROST_TUNER_N) {
            ++t->fill;
        }
    }
    if (t->fill == FROST_TUNER_N && t->phase == TUNER_IDLE) {
        FROST_TUNER_FAR(frost_tuner_snapshot)(t);
        FROST_TUNER_PAD(58);
        return; /* analysis starts next block */
    }
    if (t->phase == TUNER_COARSE) {
        unsigned stop = t->step + FROST_TUNER_COARSE_PER_BLOCK;
        /* the newest window against earlier ones */
        const float *c = t->c + (FROST_TUNER_CN - FROST_TUNER_CW);
        if (stop > FROST_TUNER_CTAU_MAX + 2u) {
            stop = FROST_TUNER_CTAU_MAX + 2u;
        }
        for (; t->step < stop; ++t->step) {
            float s = 0.0f;
            const float *a = c - t->step;
            for (k = 0; k < FROST_TUNER_CW; ++k) {
                float df = c[k] - a[k];
                s += df * df;
            }
            t->d[t->step] = s;
        }
        if (t->step >= FROST_TUNER_CTAU_MAX + 2u) {
            frost_tuner_coarse_pick(t);
        }
    } else if (t->phase == TUNER_FINE) {
        const float *b = t->buf[1] + (FROST_TUNER_N - FROST_TUNER_W);
        unsigned stop = t->step + FROST_TUNER_FINE_PER_BLOCK;
        if (stop > 2u * FROST_TUNER_FINE + 1u) {
            stop = 2u * FROST_TUNER_FINE + 1u;
        }
        for (; t->step < stop; ++t->step) {
            float s = 0.0f;
            const float *a = b - t->fine0 - t->step;
            for (k = 0; k < FROST_TUNER_W; ++k) {
                float df = b[k] - a[k];
                s += df * df;
            }
            t->fd[t->step] = s;
        }
        if (t->step >= 2u * FROST_TUNER_FINE + 1u) {
            frost_tuner_fine_pick(t);
        }
    }
}
