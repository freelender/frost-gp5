#ifndef FROST_TAPE_SAT_H
#define FROST_TAPE_SAT_H
/* TAPESAT ("TAPE SATURATOR" on the pedal screen): a mono tape-recording
 * colour, not an echo (see effects/tape for the TAPE delay). The signal is
 * pre-emphasized like a tape recorder's record EQ, saturated, and de-emphasized
 * by the exact inverse filter, so quiet playing stays flat and loud highs
 * compress. A playback head bump near 85 Hz and a gap-loss low-pass finish it.
 *
 *   pre  = one-pole high shelf (record EQ)
 *   sat  = soft clip with ADAA1, plus a one-pole lift for ADAA1's treble droop
 *   wet  = inverse of the record shelf
 *   wet += head bump (TPT band-pass, Q = 1 at 85 Hz)
 *   wet  = gap-loss low-pass (TONE), DC block, drive makeup, MIX, LEVEL
 *
 * DRIVE 0..100 is record gain (1x..28x) with automatic makeup, BIAS 0..100
 * goes from slight even-harmonic warmth to symmetric, TONE 0..100 sets the
 * gap-loss corner (2..20 kHz, 60 = about 8 kHz), MIX is dry/tape and LEVEL
 * follows the drive convention (50 = unity, 100 = +12 dB, 0 = mute).
 * About 9 floats of state (36 B), no workspace, no libm in the audio path,
 * no delay line (no flutter buffer). Separate from TAPE (ID 42), which keeps
 * its own echo and modulation. */
typedef struct {
    float pre;          /* record pre-emphasis low-pass state */
    float de;           /* playback de-emphasis low-pass state */
    float tone;         /* gap-loss low-pass state */
    float lift;         /* ADAA1 treble-droop compensator */
    float aa;           /* ADAA1 previous clipper input */
    float bump1, bump2; /* head-bump TPT SVF integrators */
    float dcx, dcy;     /* DC blocker */
} FrostTapeSat;
void frost_tapesat_reset(FrostTapeSat *s);
float frost_tapesat_sample(FrostTapeSat *s, float x, const float *p);
void frost_tapesat_block(void *state,
                         const float *x,
                         float *y,
                         unsigned n,
                         const float *p,
                         const float *p_start); /* settled block entry */
#endif
