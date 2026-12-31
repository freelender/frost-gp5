#ifndef FROST_ACOUSTIC_H
#define FROST_ACOUSTIC_H
/* Local histories only: no cabinet/delay workspace or shared instance state. */
typedef struct {
    float z[8];
    float hp;
    float top;
    float air;
    float excite_lp;
    float excite_hp;
    float excite_out;
    float fast;
    float slow;
} FrostAcoustic;
void frost_acoustic_reset(FrostAcoustic *s);
float frost_acoustic_sample(FrostAcoustic *s, float x, const float *p);
void frost_acoustic_block(void *state,
                          const float *x,
                          float *out,
                          unsigned n,
                          const float *p,
                          const float *p_start); /* settled block entry */
#endif
