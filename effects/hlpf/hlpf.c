#include "hlpf.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_hlpf_reset(FrostHlpf *s)
{
    memset(s, 0, sizeof(*s));
}

static inline __attribute__((always_inline)) void frost_pass_block(
    FrostPassSection *s, float *y, unsigned n, const float *p, unsigned high, unsigned order)
{
    const float phase = p[0] * (0.5f / FROST_FS);
    const float g = frost_sin01(phase) / frost_sin01(phase + 0.25f);
    if (order & 1u) {
        const float a = g / (1.0f + g);
        float z = s->first;
        for (unsigned i = 0; i < n; ++i) {
            const float x = y[i];
            const float v = a * (x - z);
            const float low = z + v;
            z = low + v;
            y[i] = high ? x - low : low;
        }
        s->first = z;
    } else {
        s->first = 0.0f;
    }
    const float k = 1.0f / p[1];
    const float a = 1.0f / (1.0f + g * (g + k));
    const unsigned stages = order / 2u;
    for (unsigned j = 0; j < stages; ++j) {
        float z0 = s->z[2u * j];
        float z1 = s->z[2u * j + 1u];
        for (unsigned i = 0; i < n; ++i) {
            const float x = y[i];
            const float band = (z0 + g * (x - z1)) * a;
            const float low = z1 + g * band;
            z0 = 2.0f * band - z0;
            z1 = 2.0f * low - z1;
            y[i] = high ? x - k * band - low : low;
        }
        s->z[2u * j] = z0;
        s->z[2u * j + 1u] = z1;
    }
    for (unsigned j = 2u * stages; j < 4u; ++j) {
        s->z[j] = 0.0f;
    }
}

FROST_HOT FROST_NOINLINE FROST_OVL(hlpf) static void hlpf_process(
    FrostHlpf *s, const float *x, float *y, unsigned n, const float *p)
{
    if (!n) {
        return;
    }
    for (unsigned i = 0; i < n; ++i) {
        y[i] = x[i];
    }
    const unsigned hp = frost_pass_order(p[4]);
    const unsigned lp = frost_pass_order(p[5]);
    if (hp && p[0] > 20.5f) {
        frost_pass_block(&s->hp, y, n, p, 1u, hp);
    } else {
        memset(&s->hp, 0, sizeof(s->hp));
    }
    if (lp && p[2] < 17999.0f) {
        frost_pass_block(&s->lp, y, n, p + 2, 0u, lp);
    } else {
        memset(&s->lp, 0, sizeof(s->lp));
    }
    s->tick += n;
    if ((s->tick & 63u) < n) {
        FrostPassSection *sections[] = {&s->hp, &s->lp};
        for (unsigned j = 0; j < 2u; ++j) {
            FrostPassSection *section = sections[j];
            if (frost_absf(section->first) < 1e-20f) {
                section->first = 0.0f;
            }
            for (unsigned i = 0; i < 4u; ++i) {
                if (frost_absf(section->z[i]) < 1e-20f) {
                    section->z[i] = 0.0f;
                }
            }
        }
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(hlpf) void frost_hlpf_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start)
{
    FrostHlpf *s = state;
    unsigned pos = 0;
    (void)p_start;
    while (pos < n) {
        unsigned count = 64u - (s->tick & 63u);
        if (count > n - pos) {
            count = n - pos;
        }
        hlpf_process(s, x + pos, y + pos, count, p);
        pos += count;
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(hlpf)
float frost_hlpf_sample(FrostHlpf *s, float x, const float *p)
{
    float y;
    frost_hlpf_block(s, &x, &y, 1u, p, 0);
    return y;
}
#include "../../engine/overlay_far_off.h"
