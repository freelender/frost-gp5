#include "drop_tune.h"
#include <stddef.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* Overlay module (FROST_OVL(drop)): everything below is self-contained
 * arithmetic, no calls out of the module; the pitch-shifting functions are
 * this module's own copy (drop_ps_*). */
#define FROST_PS_PREFIX drop
#define FROST_PS_FN FROST_HOT FROST_NOINLINE FROST_OVL(drop) static
/* size-optimized (was FROST_PS_SMALL FROST_COLD) */
#define FROST_PS_FN_SMALL FROST_HOT FROST_NOINLINE FROST_OVL_OS(drop) static
#define FROST_PS_LOWER_ONLY 1
/* A partial low-string waveform can match a tiny jump; require the long
 * confirmation to agree with the normal clean-splice threshold. */
#define FROST_PS_CONFIRM_MARGIN 0.0f
#include "../common/pitch_shift_impl.h"
#undef FROST_PS_PREFIX
#undef FROST_PS_FN
#undef FROST_PS_LOWER_ONLY
typedef char frost_drop_history_fits[(sizeof(FrostPsHistory) == sizeof(FrostModulation)) ? 1 : -1];
/* 2^(-n/12), n = 1..6 (the only table: DSP code flash has no room for more). */
static const float drop_ratio[6] = {
    0.94387431f, 0.89089872f, 0.84089642f, 0.79370053f, 0.74915354f, 0.70710678f};
/* Splicer settings, kept in the slot state and rebuilt when DROP changes;
 * field stores keep the constants in this module's code. */
static inline __attribute__((always_inline)) void drop_config(FrostPsConfig *c, float ratio)
{
    c->ratio = ratio;
    c->dmin = FROST_DROP_MIN_DISTANCE;
    c->dmax = FROST_DROP_MAX_DISTANCE;
    c->jmin = FROST_DROP_JUMP_MIN;
    c->jmax = FROST_DROP_JUMP_MAX;
    c->good = FROST_DROP_GOOD;
    c->every = FROST_DROP_EVERY;
    c->phase = 0u;
    c->refresh = 1u;
    c->fade_min = 128u;
    c->fade_max = FROST_DROP_FADE_MAX;
}
void frost_drop_reset(FrostDropTune *s)
{
    /* Everything after the workspace pointer starts at zero: input filters,
     * an idle splicer and cfg.ratio = 0, so the first sample builds cfg. */
    if (s->ring) {
        frost_ps_zero(s->ring, sizeof(FrostPsHistory));
    }
    frost_ps_zero(&s->in, sizeof *s - offsetof(FrostDropTune, in));
    s->head.d_old = FROST_DROP_MIN_DISTANCE;
    s->head.d = s->head.d_old;
}
/* 2026-12-24: speed-optimized (was FROST_OVL_OS). Under Os GCC used VMLA (3 cycles on the M4) where
 * O2 uses VMUL+VADD (2), among other speed choices; output bit for bit. */
FROST_HOT FROST_NOINLINE FROST_OVL(drop) void frost_drop_block(
    void *state, const float *x, float *y, unsigned count, const float *p, const float *p_start)
{
    FrostDropTune *s = (FrostDropTune *)state;
    FrostPsHistory *h = (FrostPsHistory *)(void *)s->ring;
    unsigned i;
    unsigned k = (unsigned)(p[0] + 0.5f);
    const float mix = p[1] * 0.01f;
    (void)p_start;
    if (k > 5u) {
        k = 5u;
    }
    if (s->cfg.ratio != drop_ratio[k]) {
        drop_config(&s->cfg, drop_ratio[k]);
    }
    for (i = 0; i < count; ++i) {
        const float in = x[i];
        const unsigned onset = drop_ps_input(&s->in, h, in, 0u, FROST_DROP_HOLD);
        if (onset && s->head.d > FROST_DROP_MIN_DISTANCE + 32.0f) {
            frost_ps_jump(&s->head, FROST_DROP_MIN_DISTANCE, 48u);
        }
        y[i] = in + mix * (drop_ps_splice(&s->head, h, &s->cfg, !h->hold) - in);
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(drop)
float frost_drop_sample(FrostDropTune *s, float x, const float *p)
{
    float y;
    frost_drop_block(s, &x, &y, 1u, p, 0);
    return y;
}
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
/* Keep the following XFLASH addresses after shrinking this module by 36
 * bytes. The loader copies only .ovl.drop. */
__attribute__((section(".ovl_gap.drop"), used, noinline, naked)) void frost_drop_layout_gap(void)
{
    __asm__ volatile(".space 36");
}
#endif
#include "../../engine/overlay_far_off.h"
