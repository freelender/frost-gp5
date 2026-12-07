#ifndef FROST_BROWNFACE_H
#define FROST_BROWNFACE_H
/* BRTREM ("BROWN TREM" on the pedal screen): a harmonic tremolo in the Fender
 * Brownface style, the user's own design adapted to Frost. A Cytomic/TPT
 * state-variable filter (Q = 0.707) splits the guitar at FREQ into low and
 * high bands; one LFO swings the two in opposite phase:
 *   gain_lp = 1 - depth + depth*lfo,  gain_hp = 1 - depth*lfo   (lfo 0..1)
 *   out = (lp*gain_lp - hp*gain_hp) * (1 + 0.22*depth)
 * The high band is SUBTRACTED: with an SVF at Q 0.707, lp + hp has a notch at
 * the crossover, while lp - hp has none: at DEPTH 0 its magnitude is 1 well away
 * from FREQ and rises to +3 dB (x1.414) at FREQ itself, |H|^2 = 1 + 2r^2/(1+r^4),
 * r = f/FREQ (not a perfect all-pass, but no hole). The 1 + 0.22*depth factor
 * replaces a LEVEL knob.
 * MODE STD is a plain amplitude tremolo (gain 1 - depth*(1 - lfo)).
 * LFO shape: 0 = triangle, 50 = sine-like parabola t*(2 - |t|), 100 = soft
 * square (the parabola driven by up to 3.5 and shaped by 1.5d - 0.5d^3),
 * linear morphs between. Phase-continuous at any RATE.
 * Parameters (library human units): RATE 0.2..12 Hz, DEPTH 0..100, FREQ
 * 250..2000 Hz, SHAPE 0..100, MODE HARM/STD. Mono; the stereo variant of the
 * original (opposite LFO phase per channel) is dropped: Frost blocks are mono.
 * Separate from H-TREM (effects/extras, ID 55), which keeps its own behaviour.
 * No libm, no divide per sample (one per block), no latency, no workspace. */
typedef struct { float phase,ic1,ic2; } FrostBrownface;
void frost_brownface_reset(FrostBrownface *s);
float frost_brownface_sample(FrostBrownface *s,float x,const float *p);
void frost_brownface_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
