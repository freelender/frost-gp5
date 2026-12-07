#ifndef FROST_SHIMMER_H
#define FROST_SHIMMER_H
/* SHIMMER: an echo whose repeats climb an octave each time round and smear into a
 * pad, the "shimmer" sound of ambient guitar. Frost's own design, built to cost no
 * more than TAPE: it shares the delay-class ring (one delay-class block per chain)
 * and runs its echo path at 22,050 Hz like TAPE (frost_dr_*, delay.h).
 *  - The ring holds the input plus the feedback (int16, as TAPE).
 *  - Octave up: two taps read the ring at twice the speed (their distance shrinks
 *    one half-rate sample per sample over a 1,024-sample grain), crossfaded with
 *    triangular windows so each tap jumps back while silent. Integer distances:
 *    no interpolation.
 *  - SHIMMER mixes that octave with the plain repeat; it is what you hear and what
 *    is fed back, so every repeat goes up another octave (until TONE darkens it).
 *  - SMEAR: two allpass diffusers (15 and 32 ms) in the repeat path, kept in the
 *    ring's spare words after the echo line.
 *  - TONE: two one-pole low-passes (1.5..7 kHz, they also keep the octave's
 *    folding low) and an 80 Hz high-pass in the loop.
 * Parameters (library human units): TIME 60..750 ms, REPEAT, MIX, SHIMMER, TONE,
 * SMEAR 0..100, TAIL OFF/ON. No sine, no divide, no out-of-line call per sample. */
#include "../delay/delay.h"
#define FROST_SHIMMER_GRAIN 1024u       /* half-rate samples (46 ms), power of two */
#define FROST_SHIMMER_AP1 331u          /* allpass lengths, half-rate samples (15 / 32 ms) */
#define FROST_SHIMMER_AP2 709u
/* The diffusers delay the repeat by their lengths (the bulk of an allpass's response):
 * the echo tap is read that much earlier, so repeats keep TIME (TIME >= 60 ms > 47 ms). */
#define FROST_SHIMMER_AP_DELAY (FROST_SHIMMER_AP1+FROST_SHIMMER_AP2)
#define FROST_SHIMMER_AP1_BASE FROST_DELAY_PCM                         /* spare ring words */
#define FROST_SHIMMER_AP2_BASE (FROST_DELAY_PCM+FROST_SHIMMER_AP1)
typedef char FrostShimmerRingFits[(FROST_SHIMMER_AP2_BASE+FROST_SHIMMER_AP2<=FROST_DELAY_WORDS)?1:-1];
typedef struct { FrostDelay *ring; float distance,lp[2],hp; unsigned grain,ap1,ap2; } FrostShimmer;
void frost_shimmer_reset(FrostShimmer *s);
float frost_shimmer_sample(FrostShimmer *s,float x,const float *p);
void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
