#ifndef FROST_AUTOWAH_H
#define FROST_AUTOWAH_H
typedef struct {
    float env;
    float z[4];
    float phase;
    float g[2];
    float damping;
    unsigned n;
    float sub;
} FrostAutowah; /* sub: INSTR BASS clean lows */
void frost_autowah_reset(FrostAutowah *s);
float frost_autowah_sample(FrostAutowah *s, float x, const float *p);
void frost_autowah_block(void *state,
                         const float *x,
                         float *out,
                         unsigned n,
                         const float *p,
                         const float *p_start); /* settled block entry */
#endif
