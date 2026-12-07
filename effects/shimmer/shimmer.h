#ifndef FROST_SHIMMER_H
#define FROST_SHIMMER_H
/* SHIMMER: a shimmer reverb. A dense reverb whose tail climbs an octave each time it goes
 * round, so held chords bloom into a high, glassy pad (the "shimmer" of ambient guitar).
 * Frost's own design, built to cost no more than TAPE: it runs at 22,050 Hz on the
 * delay-class ring (frost_dr_*, delay.h), so it takes the chain's one delay memory.
 *  - Input: two allpass diffusers smear the attack.
 *  - Tank: four delay lines (136..185 ms at SIZE 100) mixed by a 4x4 Hadamard matrix
 *    (adds only), each damped by a one-pole low-pass (TONE), fed back at DECAY.
 *  - Shimmer: the tank's sum is written to a pitch buffer and read back an octave up
 *    (two 93 ms grains reading at double speed, triangular crossfade); SHIMMER blends that
 *    octave into the feedback, so the tail rises octave by octave.
 *  - Ring words: four 4,096-word line regions, a 4,096-word pitch buffer, 512 and 1,024
 *    words for the diffusers; power-of-two regions, so every index is one mask. After a
 *    reset the ring is cleared in pieces over 16 blocks (23 ms, dry meanwhile).
 * Parameters (library human units): DECAY, SHIMMER, MIX, TONE, SIZE 0..100, TAIL OFF/ON.
 * No sine, no divide, no out-of-line call per sample. */
#include "../delay/delay.h"
#define FROST_SHIMMER_LINE 4096u                 /* words per tank line region (mask 4095) */
#define FROST_SHIMMER_PITCH (4u*FROST_SHIMMER_LINE)
#define FROST_SHIMMER_GRAIN 2048u                /* half-rate samples (93 ms), power of two */
#define FROST_SHIMMER_AP1 (FROST_SHIMMER_PITCH+FROST_SHIMMER_LINE)   /* 512-word region */
#define FROST_SHIMMER_AP2 (FROST_SHIMMER_AP1+512u)                   /* 1,024-word region */
typedef char FrostShimmerRingFits[(FROST_SHIMMER_AP2+1024u<=FROST_DELAY_WORDS)?1:-1];
#define FROST_SHIMMER_WORDS (FROST_SHIMMER_AP2+1024u)   /* ring words used (even) */
typedef struct { FrostDelay *ring; float lp[5]; unsigned n,clear; } FrostShimmer;
void frost_shimmer_reset(FrostShimmer *s);
float frost_shimmer_sample(FrostShimmer *s,float x,const float *p);
void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
