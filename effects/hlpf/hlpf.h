#ifndef FROST_HLPF_H
#define FROST_HLPF_H
/* The original 12 and 24 dB/oct choices keep their stored option numbers. */
static inline unsigned frost_pass_order(float raw)
{
    const unsigned v = (unsigned)(raw + 0.5f);
    return v == 0u ? 2u : v == 1u ? 4u : v == 3u ? 1u : v == 4u ? 3u : 0u;
}
typedef struct {
    float z[4];
    float first;
} FrostPassSection;
typedef struct {
    FrostPassSection lp;
    FrostPassSection hp;
    unsigned tick;
} FrostHlpf;
void frost_hlpf_reset(FrostHlpf *s);
float frost_hlpf_sample(FrostHlpf *s, float x, const float *p);
void frost_hlpf_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
#endif
