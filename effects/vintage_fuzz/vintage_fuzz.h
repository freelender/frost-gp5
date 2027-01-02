#ifndef FROST_VINTAGE_FUZZ_H
#define FROST_VINTAGE_FUZZ_H
#include "../common/frost_bass.h"
typedef struct {
    float previous;
    float lp;
    float hp;
    float bias;
    float aa[2]; /* 32d ADAA states */
    FrostBassSplit bass;
} FrostVintageFuzz;
void frost_vintage_fuzz_reset(FrostVintageFuzz *s);
float frost_vintage_fuzz_sample(FrostVintageFuzz *s, float x, const float *p);
void frost_vintage_fuzz_block(void *state,
                              const float *x,
                              float *out,
                              unsigned n,
                              const float *p,
                              const float *p_start); /* settled block entry */
#endif
