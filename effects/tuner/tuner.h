#ifndef FROST_TUNER_H
#define FROST_TUNER_H
/* Stage 2c tuner (docs/User%20Guide.md): two-pass YIN pitch detection on the input.
 * Capture: one-pole low-pass, decimated to 24 kHz, 1942 samples (81 ms) in a
 * ring. Every HOP new samples (30 ms) the newest 1942 are copied and analysed
 * while the ring keeps filling, so a reading follows the string closely.
 * Pass 1 (coarse): the window averaged 4:1 to 6 kHz, YIN cumulative-mean-
 * normalized difference over lags 4..226 (1500 Hz down to 26.5 Hz), window 256:
 * picks the period without octave errors. Pass 2 (fine): the raw difference at
 * 24 kHz (window 1024) for the 9 lags around 4x the coarse period, minimum
 * plus parabolic interpolation. Work is bounded per audio block (a few
 * thousand multiply-adds), about 32 readings a second. Memory is BORROWED from
 * a caller buffer (the delay workspace: the tuner mutes the output; the delay
 * history is reset on exit). No allocation. */
#include <stdint.h>
#define FROST_TUNER_RATE 24000.0f
#define FROST_TUNER_W 1024u /* fine window, 24 kHz */
/* at 24 kHz the same lowest note takes longer lags: 26.5 Hz. (1942: the code keeps its size) */
#define FROST_TUNER_N 1942u
/* new samples between readings; an analysis takes about 480 */
#define FROST_TUNER_HOP 720u
#define FROST_TUNER_CW 256u                 /* coarse window, 6 kHz */
#define FROST_TUNER_CN (FROST_TUNER_N / 4u) /* 485 coarse samples */
#define FROST_TUNER_CTAU_MIN 4u
#define FROST_TUNER_CTAU_MAX 226u
#define FROST_TUNER_FINE 4 /* +-4 lags around 4x the coarse period */
#define FROST_TUNER_COARSE_PER_BLOCK 20u
#define FROST_TUNER_FINE_PER_BLOCK 5u
/* Input levels, mean square: */
#define FROST_TUNER_LOUD 1e-6f   /* -60 dBFS: any pitch counts */
#define FROST_TUNER_QUIET 1e-7f  /* -70 dBFS: a new note counts if it is clear */
#define FROST_TUNER_SILENT 1e-9f /* -90 dBFS: nothing; down to here a note rings out */
#define FROST_TUNER_RISE 2.0f    /* +3 dB: a new pluck */
/* Hz: mains harmonics up to here are ignored below LOUD */
#define FROST_TUNER_HUM_MAX 310.0f
/* Clarity a pitch below LOUD needs; hum and noise pull a less clear one off: */
#define FROST_TUNER_CLEAR 0.9f /* a new note */
#define FROST_TUNER_SAME 0.85f /* the note it had (a real string often reads 0.8 to 0.9) */
#define FROST_TUNER_BYTES                                                                          \
    ((2u * FROST_TUNER_N + FROST_TUNER_CN + FROST_TUNER_CTAU_MAX + 2u + 2u * FROST_TUNER_FINE +    \
      1u) *                                                                                        \
     4u)
typedef struct {
    /* borrowed: capture ring and the copy under analysis, coarse samples, coarse d, fine d */
    float *buf[2];
    float *c;
    float *d;
    float *fd;
    unsigned active;
    unsigned fill;
    unsigned cap;
    float low; /* the lowest level since the last pitch that counted */
    unsigned step;
    unsigned phase;
    unsigned odd;
    unsigned fine0;
    float lp;
    float pair;
    float level;
    float held;    /* the last pitch that counted, Hz (0 = none) */
    float freq;    /* last estimate, Hz (0 = none) */
    float clarity; /* 1 - normalized difference at the coarse lag (0..1) */
    uint32_t seq;  /* increments with every finished analysis */
} FrostTuner;
/* 1 = started (mem large enough). */
int frost_tuner_start(FrostTuner *t, void *mem, unsigned bytes);
void frost_tuner_stop(FrostTuner *t);
/* One audio block of input: capture + a bounded slice of analysis. */
void frost_tuner_block(FrostTuner *t, const float *x, unsigned n);
#endif
