#ifndef FROST_TREBLE_BOOST_H
#define FROST_TREBLE_BOOST_H
typedef struct {
    float hp;
    float dc;
    float lp;
} FrostTrebleBoost;
void frost_treble_boost_reset(FrostTrebleBoost *s);
float frost_treble_boost_sample(FrostTrebleBoost *s, float x, const float *p);
void frost_treble_boost_block(void *state,
                              const float *x,
                              float *y,
                              unsigned n,
                              const float *p,
                              const float *p_start); /* settled block entry */
#endif
