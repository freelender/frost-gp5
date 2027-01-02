#ifndef FROST_ANALOG_ROUTE_STATE_H
#define FROST_ANALOG_ROUTE_STATE_H
#include <stdint.h>
/* TEST ONLY: sample-block sequencing, not an electrically validated switch.
 * State in volatile RAM only. Neither helper accesses hardware or flash.
 * 16 consecutive muted 64-sample blocks allow both DMA halves to drain.
 * This interval is a conservative hypothesis, not a measured settle time. */
#define FROST_ANA_DRAIN_BLOCKS 16u
enum FrostAnaPhase { FROST_ANA_IDLE, FROST_ANA_DRAIN, FROST_ANA_ON, FROST_ANA_RETURN };
enum FrostAnaAction { FROST_ANA_NO_CHANGE, FROST_ANA_SELECT, FROST_ANA_NORMAL };
typedef struct {
    unsigned phase;
    unsigned count;
    unsigned blocked;
} FrostAnaState;
static inline unsigned ana_want(FrostAnaState *s, unsigned request, unsigned eligible)
{
    if (!request) {
        s->blocked = 0;
    } else if (!eligible) {
        s->blocked = 1;
    }
    return request && eligible && !s->blocked;
}
static inline unsigned ana_mute(const FrostAnaState *s, unsigned want)
{
    return want || s->phase != FROST_ANA_IDLE;
}
/* Called after filling a real DAC buffer. 'silent' means gain zero and
 * no known late DMA block; not a measurement of analog signal amplitude. */
static inline enum FrostAnaAction ana_step(FrostAnaState *s, unsigned want, unsigned silent)
{
    switch (s->phase) {
    case FROST_ANA_IDLE:
        if (want) {
            s->phase = FROST_ANA_DRAIN;
            s->count = 0;
        }
        break;
    case FROST_ANA_DRAIN:
        if (!want) {
            s->phase = FROST_ANA_IDLE;
            s->count = 0;
        } else if (!silent) {
            s->count = 0;
        } else {
            ++s->count;
            if (s->count == FROST_ANA_DRAIN_BLOCKS) {
                s->phase = FROST_ANA_ON;
                s->count = 0;
                return FROST_ANA_SELECT;
            }
        }
        break;
    case FROST_ANA_ON:
        if (!want) {
            s->phase = FROST_ANA_RETURN;
            s->count = 0;
            return FROST_ANA_NORMAL;
        }
        break;
    case FROST_ANA_RETURN:
        if (!silent) {
            s->count = 0;
        } else {
            ++s->count;
            if (s->count == FROST_ANA_DRAIN_BLOCKS) {
                s->phase = FROST_ANA_IDLE;
                s->count = 0;
            }
        }
        break;
    default:
        s->phase = FROST_ANA_RETURN;
        s->count = 0;
        s->blocked = 1;
        return FROST_ANA_NORMAL;
    }
    return FROST_ANA_NO_CHANGE;
}
/* Loader quiet/fault escape: restore route before acknowledgments, keep the
 * digital output muted during recovery, and require a new bypass request. */
static inline enum FrostAnaAction ana_force_normal(FrostAnaState *s)
{
    s->blocked = 1;
    if (s->phase == FROST_ANA_ON) {
        s->phase = FROST_ANA_RETURN;
        s->count = 0;
        return FROST_ANA_NORMAL;
    }
    if (s->phase == FROST_ANA_DRAIN) {
        s->phase = FROST_ANA_IDLE;
        s->count = 0;
    }
    return FROST_ANA_NO_CHANGE;
}
#endif
