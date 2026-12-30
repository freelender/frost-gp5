#ifndef FROST_OPTO_H
#define FROST_OPTO_H
/* OPTO ("OPTICAL COMPRESSOR"): a studio levelling compressor with a light cell. The
 * detector listens to the compressed signal (feedback, as the original does), so
 * the ratio grows gently towards 3:1 and louder playing never comes out
 * quieter. The cell has two parts, both with about 10 ms of attack: one lets go in 60 ms,
 * the other in 1.2 s, so the level comes back half at once and then slowly.
 *
 * PEAK 0..100 (0 = no reduction), GAIN -6..+18 dB, MIX 0..100 (parallel
 * compression), WARMTH 0..100 (a soft, slightly uneven output stage; 0 = none).
 * INSTR GTR / BASS (the detector ignores the lows under 100 Hz and attacks in 20 ms).
 * The gain is computed every eighth sample and glides in between. No workspace. */
typedef struct {
    /* the cell's two parts */
    float fast;
    float slow;
    /* gain now, and at the next update */
    float g;
    float gt;
    unsigned cnt; /* samples to the next update */
    /* DC blocker on what WARMTH adds */
    float dcx;
    float dcy;
    float sc; /* INSTR BASS: the detector's 100 Hz split */
} FrostOpto;
void frost_opto_reset(FrostOpto *s);
float frost_opto_sample(FrostOpto *s, float x, const float *p);
void frost_opto_block(void *state,
                      const float *x,
                      float *y,
                      unsigned n,
                      const float *p,
                      const float *p_start); /* settled block entry */
#endif
