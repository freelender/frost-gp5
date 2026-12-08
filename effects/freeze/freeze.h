#ifndef FROST_FREEZE_H
#define FROST_FREEZE_H
/* FREEZE: holds the last moment of the guitar as a sustained pad (a "freeze" or drone pedal).
 * The dry signal always passes at unity, so you play over the held sound.
 *
 *  - Recording: the input goes into a ring of FROST_FREEZE_LEN (8,192) samples, 186 ms at
 *    44.1 kHz, in the chain's delay workspace (int16, as SHIMMER).
 *  - HOLD ON: that ring is frozen. Two read heads, half a ring (4,096) apart, loop over it,
 *    one forwards and one backwards, each under an equal-power window that is zero at the
 *    ring's seam (where the newest and oldest samples meet), so the loop has no clicks and
 *    no 3 dB dip (pulse) between the heads.
 *  - Two short allpasses (487 and 751 samples, 11 and 17 ms, g = 0.65) diffuse the loop so
 *    its 186 ms period does not stand out; TONE is a one-pole low-pass (800 Hz .. 16 kHz)
 *    so the drone sits under a clean guitar.
 *  - Envelope: a one-pole follower; to 1 with HOLD ON at RISE (10 ms .. 2 s), to 0 with HOLD
 *    OFF at FALL (20 ms .. 4 s).  y = x + drone * envelope * LEVEL.
 *  - Two rings: the one being recorded and the one being played. HOLD ON swaps them, so
 *    recording goes on in the other ring while a drone plays, and a drone that fades out
 *    after HOLD OFF is never overwritten. If HOLD comes ON again while the last drone is
 *    still fading, the old drone fades out at FALL while the new one rises (a crossfade,
 *    no click); recording waits until the old one has gone.
 *  - After a reset the workspace holds another effect's words: it is cleared in pieces over
 *    the first 1,024 samples (dry only meanwhile). A preset loaded with HOLD already ON does
 *    not freeze until HOLD goes OFF and ON again (it would only freeze silence).
 * Parameters (library human units): HOLD OFF/ON, RISE, FALL, TONE, LEVEL 0..100.
 * No libm, no divide in the sample loop. */
#include "../delay/delay.h"
#define FROST_FREEZE_LEN 8192u                   /* samples a ring (power of two) */
#define FROST_FREEZE_AP1 487u                    /* 11 ms (prime) */
#define FROST_FREEZE_AP2 751u                    /* 17 ms (prime) */
#define FROST_FREEZE_WORDS (2u*FROST_FREEZE_LEN+FROST_FREEZE_AP1+FROST_FREEZE_AP2)
typedef char FrostFreezeRingFits[(FROST_FREEZE_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned rec;          /* write position in the recording ring */
    unsigned play;         /* the ring being played (0 / 1); the other one records */
    unsigned seam,r;       /* the played ring's frozen write position and its read phase */
    unsigned oseam,orr;    /* the same for the old drone still fading (crossfade) */
    unsigned a1,a2;        /* allpass positions */
    unsigned clear;        /* samples of the reset clear done (1,024 = ready) */
    unsigned hold;         /* HOLD in the last sample (edge detection) */
    float env,oenv;        /* drone and old-drone envelopes */
    float tone;            /* TONE low-pass state */
} FrostFreeze;
void frost_freeze_reset(FrostFreeze *s);
float frost_freeze_sample(FrostFreeze *s,float x,const float *p);
void frost_freeze_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
