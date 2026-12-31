#ifndef FROST_PLATE_H
#define FROST_PLATE_H
/* PLATE: a plate reverb from synthesis.guru (the PLATE of its effects rack, sg-fx.js), by Shay
 * Shezifi, contributed under the MIT license. A figure-of-eight tank in the manner of Dattorro's
 * plate: four input diffusers, two cross-fed branches with a slowly modulated allpass, a long
 * delay, damping and a second allpass each, stereo from seven taps a side. The sound follows the
 * original; on the pedal:
 *  - Rate: the ring's 24,000 Hz path (frost_dr_*, delay.h); the mid comes back through frost_dr_out
 * on rate.a, the STEREO side through the same on rate.b.
 *  - Size: the original tank (Dattorro's lengths at 29,761 Hz) at 74 %, so the tank and its 200 ms
 * pre-delay fit the ring words before ANT DELAY's tail (FROST_ANTDLY_OFF): PLATE takes the whole
 * delay memory but leaves ANT DELAY's slapback beside it. The line gain is raised to the power 0.74
 * so the decay time is the original's.
 *  - Input: the high-passed (150 Hz) and twice low-passed (5 kHz) mono input, a ten-stage
 * first-order dispersion chain (a = 0.6), four Schroeder allpasses (0.75, 0.75, 0.625, 0.625).
 *  - Modulation: the first allpass of each branch reads through a parabolic sine LFO (0.55 and 0.71
 * Hz),
 *    +/- 12 (A) and 14 (B) core samples at MOD 25, up to 4 x at MOD 100.
 *  - Words: one window of FROST_PLATE_WORDS int16 words in the delay ring, one pointer (a word
 * written at step t sits at base - t). Each word is an IEEE half float of value x 2,048 (Frost's
 * reverb tail codec, effects/reverb/reverb16.h), so a fading tail keeps its resolution down to -150
 * dBFS. After a reset the window is cleared in pieces over the first 1,024 samples (21 ms, dry only
 * meanwhile). MIX: the wet comes up to 1.4 x at 100; the dry stays at unity up to 50 and fades out
 * to 0 at 100. Parameters (library human units): DECAY, TONE, MOD, MIX 0..100, PREDELAY 0..200 ms,
 * TAIL OFF/ON (last). No libm, no divide or out-of-line call in the sample loop. Filter states
 * under 1e-20 go to exact zero every 64 core steps (keyed on the tank pointer, so the block and
 * sample entries agree). */
#include "../delay/delay.h"
#include "../../engine/metadata.h"
#define FROST_PLATE_WORDS 18432u /* = FROST_ANTDLY_OFF: ANT DELAY's tail stays free */
typedef char FrostPlateLeavesAntDelay
    [(FROST_PLATE_WORDS <= FROST_ANTDLY_OFF && FROST_ANTDLY_OFF <= FROST_DELAY_WORDS) ? 1 : -1];
typedef struct {
    FrostDelay *ring; /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned t;       /* tank pointer (core steps, wraps at FROST_PLATE_WORDS) */
    unsigned clear;   /* output samples of the reset clear done (1,024 = ready) */
    float hp;
    float lp1;
    float lp2; /* input band: 150 Hz high-pass, two 5 kHz low-pass poles */
    float dx[10];
    float dy[10]; /* input dispersion: each stage's last input and output */
    float alp;
    float blp; /* the branches' TONE damping */
    float pha;
    float phb; /* the two LFO phases (0..1) */
    float pre; /* PREDELAY now, in core samples (glides to the knob) */
} FrostPlate;
void frost_plate_reset(FrostPlate *s);
float frost_plate_sample(FrostPlate *s, float x, const float *p);
void frost_plate_block(void *state,
                       const float *x,
                       float *y,
                       unsigned n,
                       const float *p,
                       const float *p_start); /* settled block entry */
#endif
