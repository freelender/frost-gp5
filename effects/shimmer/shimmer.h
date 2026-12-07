#ifndef FROST_SHIMMER_H
#define FROST_SHIMMER_H
/* SHIMMER: a shimmer reverb. A smooth plate whose tail climbs an octave each time it goes
 * round, so held chords bloom into a high, glassy pad (the "shimmer" of ambient guitar).
 * Frost's own code on the plate topology Jon Dattorro published ("Effect Design, Part 1",
 * JAES 1997), built to cost no more than TAPE: it rides the delay-class ring's 22,050 Hz
 * path (frost_dr_*, delay.h), so it takes the chain's one delay memory, and its tank runs at
 * 11,025 Hz (each pair's mean in, linear interpolation out).
 *  - Input: band-limited to 4.5 kHz, then four allpass diffusers smear the attack.
 *  - Tank: two cross-fed branches, each a slowly modulated allpass (the movement that keeps
 *    the tail from ringing metallic), a long delay, a one-pole damping low-pass (TONE), a
 *    second allpass and a second delay; DECAY scales both halves, SIZE the four delays.
 *  - Shimmer: the wet output is written to a pitch buffer and read back an octave up (two
 *    93 ms grains reading at double speed, triangular crossfade), softened by a band-pass
 *    (150 Hz..4 kHz) and fed back into the diffusers at SHIMMER, so the tail rises octave by
 *    octave without the grains' edge.
 *  - Ring words: every line lives in one 16,384-word circular region with one moving
 *    pointer, so every index is one mask. After a reset the region is cleared in pieces
 *    over the first 1,024 samples (23 ms, dry meanwhile).
 * Parameters (library human units): DECAY, SHIMMER, MIX, TONE, SIZE 0..100, TAIL OFF/ON.
 * No sine, no divide, no out-of-line call per sample. */
#include "../delay/delay.h"
#define FROST_SHIMMER_WORDS 16384u               /* ring words used (power of two) */
#define FROST_SHIMMER_GRAIN 1024u                /* quarter-rate samples (93 ms) */
typedef char FrostShimmerRingFits[(FROST_SHIMMER_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct { FrostDelay *ring; float lp[5],lfo,dir,uh,ol; unsigned n,ph,clear; } FrostShimmer;
void frost_shimmer_reset(FrostShimmer *s);
float frost_shimmer_sample(FrostShimmer *s,float x,const float *p);
void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
