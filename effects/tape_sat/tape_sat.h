#ifndef FROST_TAPE_SAT_H
#define FROST_TAPE_SAT_H
/* TAPESAT ("TAPE SATURATOR" on the pedal screen): a mono tape-recording
 * colour, not an echo (see effects/tape for the TAPE delay). The signal is
 * pre-emphasized like a tape recorder's record EQ, pushed through a magnetic
 * saturator with flux memory (hysteresis), then de-emphasized on playback.
 * A playback head bump near 85 Hz and a gap-loss low-pass finish the tone.
 *
 *   pre  = one-pole high shelf (record EQ)
 *   sat  = soft clip with flux feedback: h = drive*pre + bias + hyst*flux
 *   wet  = inverse high shelf (playback de-emphasis)
 *   wet += head bump (TPT band-pass, Q = 1 at 85 Hz)
 *   wet  = gap-loss low-pass (TONE), DC block, MIX, LEVEL
 *
 * DRIVE 0..100 is record gain (1x..28x), BIAS 0..100 trades even-harmonic
 * asymmetry for flux compression, TONE 0..100 sets the gap-loss corner
 * (2..20 kHz, 60 = about 8 kHz), MIX is dry/tape and LEVEL follows the drive
 * convention (50 = unity, 100 = +12 dB, 0 = mute).
 * About 9 floats of state (36 B), no workspace, no libm in the audio path,
 * no delay line (no flutter buffer). Separate from TAPE (ID 42), which keeps
 * its own echo and modulation. */
typedef struct {
    float pre;            /* record pre-emphasis low-pass state */
    float de;             /* playback de-emphasis low-pass state */
    float tone;           /* gap-loss low-pass state */
    float flux;           /* magnetic flux memory (feedback) */
    float aa;             /* ADAA1 previous clipper input */
    float bump1,bump2;    /* head-bump TPT SVF integrators */
    float dcx,dcy;        /* DC blocker */
} FrostTapeSat;
void frost_tapesat_reset(FrostTapeSat *s);
float frost_tapesat_sample(FrostTapeSat *s,float x,const float *p);
void frost_tapesat_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
