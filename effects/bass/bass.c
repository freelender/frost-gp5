#include "bass.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* State: 0 input high-pass, 1..4 fundamental low-pass (four one-poles at
 * 70 Hz: 24 dB/octave, so the second harmonic of the lowest guitar note,
 * E2, ends up ~18 dB under its fundamental), 5 envelope of the fundamental,
 * 6 envelope of the input, 7 flip-flop (+1/-1), 8 Schmitt armed (0/1),
 * 9 gate, 10/11 TONE low-pass, 12 TONE knob cached, 13 its coefficient. */
#define BASS_UNSET (-1000.0f)
#define BASS_RELEASE 0.999586555f /* peak followers: ~50 ms */
#define BASS_FLOOR 0.004f         /* below this input peak (about -48 dBFS) the sub fades out */
#define BASS_ARM                                                                                   \
    (-0.25f) /* the fundamental must swing this far below zero before the next cycle counts */
void frost_bass_reset(FrostBass *s)
{
    unsigned i;
    for (i = 0; i < FROST_BASS_STATE; ++i) {
        s->z[i] = 0.0f;
    }
    s->z[7] = 1.0f;
    s->z[12] = BASS_UNSET;
}
/* 2026-12-24: a block entry, the state in locals for the block (the TONE cache is checked once: the
 * knob holds over a block); the sample entry is a one-sample block. Same arithmetic per sample, the
 * same samples bit for bit. */
FROST_HOT FROST_NOINLINE FROST_OVL(bass) void frost_bass_block(
    void *state, const float *x, float *out, unsigned n, const float *p, const float *p_start)
{
    FrostBass *s = (FrostBass *)state;
    float *z = s->z;
    unsigned i;
    const float lp70 = 0.00907978074f; /* frost_onepole(70 Hz) */
    const float wet = p[0];
    const float dry = p[1];
    const float level = frost_level(p[3]);
    float z0;
    float z1;
    float z2;
    float z3;
    float z4;
    float z5;
    float z6;
    float z7;
    float z8;
    float z9;
    float z10;
    float z11;
    float tone;
    (void)p_start;
    if (!n) {
        return;
    }
    if (p[2] != z[12]) {
        z[12] = p[2];
        z[13] = frost_onepole(frost_taper_log(p[2], 100.0f, 4.32192809f));
    } /* TONE 100 Hz .. 2 kHz */
    z0 = z[0];
    z1 = z[1];
    z2 = z[2];
    z3 = z[3];
    z4 = z[4];
    z5 = z[5];
    z6 = z[6];
    z7 = z[7];
    z8 = z[8];
    z9 = z[9];
    z10 = z[10];
    z11 = z[11];
    tone = z[13];
    for (i = 0; i < n; ++i) {
        const float xi = x[i];
        float h;
        float f;
        float a;
        float u;
        float sub;
        float y;
        float ef;
        float ei;
        h = frost_hp(&z0, xi, 0.00520871499f); /* 40 Hz: hum and thumps out of the tracker */
        f = frost_lp(&z1, h, lp70);
        f = frost_lp(&z2, f, lp70);
        f = frost_lp(&z3, f, lp70);
        f = frost_lp(&z4, f, lp70);
        a = frost_absf(f);
        ef = z5 * BASS_RELEASE;
        if (a > ef) {
            ef = a;
        }
        z5 = ef;
        a = frost_absf(h);
        ei = z6 * BASS_RELEASE;
        if (a > ei) {
            ei = a;
        }
        z6 = ei;
        /* The fundamental, normalized to about +/-1 whatever the note's level, so
         * the same thresholds work on a soft high note and a hard low one. */
        u = ef > 1e-7f ? f / ef : 0.0f;
        if (u < BASS_ARM) {
            z8 = 1.0f;
        } else if (z8 != 0.0f && u >= 0.0f) {
            z8 = 0.0f;
            z7 = -z7;
        } /* upward zero crossing: one more cycle */
        /* Every other cycle inverted: half the frequency, joined at the zero crossings;
         * 0.75 below brings it back to about the input level (Node model, 30/11). */
        sub = z7 * u * ei;
        z9 += 0.00413513204f * ((ei > BASS_FLOOR ? 1.0f : 0.0f) - z9); /* gate, ~5 ms */
        sub = frost_lp(&z10, sub * z9, tone);
        sub = frost_lp(&z11, sub, tone);
        y = 0.75f * wet * 0.01f * sub + dry * 0.01f * xi;
        out[i] = frost_rail(y * level, 8.0f);
    }
    z[0] = z0;
    z[1] = z1;
    z[2] = z2;
    z[3] = z3;
    z[4] = z4;
    z[5] = z5;
    z[6] = z6;
    z[7] = z7;
    z[8] = z8;
    z[9] = z9;
    z[10] = z10;
    z[11] = z11;
}
FROST_HOT FROST_NOINLINE FROST_OVL(bass)
float frost_bass_sample(FrostBass *s, float x, const float *p)
{
    float y;
    frost_bass_block(s, &x, &y, 1u, p, 0);
    return y;
}
