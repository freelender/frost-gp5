#include "framework_host.c"
#include "../engine/control_catalog.h"
static FrostOverdrive direct[2];
API void od_reset(unsigned c)
{
    frost_overdrive_reset(&direct[c]);
}
API float od_sample(unsigned c, float x, float drive, float tone, float level)
{
    float p[3] = {drive, tone, level};
    return frost_overdrive_sample(&direct[c], x, p);
}
API int od_policy(unsigned c, unsigned slot, unsigned p)
{
    return frost_chain_set_bypass_policy(&chains[c], slot, p);
}
API float od_history(unsigned c, unsigned slot, unsigned i)
{
    FrostOverdrive *s = &chains[c].slots[slot].state.overdrive;
    if (i == 0) {
        return s->previous;
    }
    if (i == 1) {
        return s->highpass;
    }
    return s->tone;
}
API int od_meta(unsigned p, unsigned field)
{
    const FrostControlParameter *d = &frost_control_find(FROST_OVERDRIVE)->p[p];
    switch (field) {
    case 0:
        return d->minimum;
    case 1:
        return d->maximum;
    case 2:
        return d->initial;
    case 3:
        return d->scale;
    default:
        return d->step;
    }
}
API float od_bound(unsigned p, unsigned field)
{
    const FrostParameter *d = &frost_effect_find(FROST_OVERDRIVE)->parameters[p];
    if (field == 0) {
        return d->minimum;
    }
    if (field == 1) {
        return d->maximum;
    }
    return d->initial;
}
