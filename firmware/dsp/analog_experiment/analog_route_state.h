#ifndef FROST_ANALOG_ROUTE_STATE_H
#define FROST_ANALOG_ROUTE_STATE_H
#include <stdint.h>
/* TEST ONLY: sample-block sequencing, not an electrically validated switch.
 * State in volatile RAM only. Neither helper accesses hardware or flash.
 * 16 consecutive muted 64-sample blocks allow both DMA halves to drain.
 * This interval is a conservative hypothesis, not a measured settle time. */
#define ANA_DRAIN_BLOCKS 16u
enum AnaPhase { ANA_IDLE, ANA_DRAIN, ANA_ON, ANA_RETURN };
enum AnaAction { ANA_NO_CHANGE, ANA_SELECT, ANA_NORMAL };
typedef struct {
    unsigned phase, count, blocked;
} AnaState;
static inline unsigned ana_want(AnaState *s, unsigned request, unsigned eligible)
{
    if (!request) {
        s->blocked = 0;
    } else if (!eligible) {
        s->blocked = 1;
    }
    return request && eligible && !s->blocked;
}
static inline unsigned ana_mute(const AnaState *s, unsigned want)
{
    return want || s->phase != ANA_IDLE;
}
/* Called after filling a real DAC buffer. 'silent' means gain zero and
 * no known late DMA block; not a measurement of analog signal amplitude. */
static inline enum AnaAction ana_step(AnaState *s, unsigned want, unsigned silent)
{
    switch (s->phase) {
    case ANA_IDLE:
        if (want) {
            s->phase = ANA_DRAIN;
            s->count = 0;
        }
        break;
    case ANA_DRAIN:
        if (!want) {
            s->phase = ANA_IDLE;
            s->count = 0;
        } else if (!silent) {
            s->count = 0;
        } else if (++s->count == ANA_DRAIN_BLOCKS) {
            s->phase = ANA_ON;
            s->count = 0;
            return ANA_SELECT;
        }
        break;
    case ANA_ON:
        if (!want) {
            s->phase = ANA_RETURN;
            s->count = 0;
            return ANA_NORMAL;
        }
        break;
    case ANA_RETURN:
        if (!silent) {
            s->count = 0;
        } else if (++s->count == ANA_DRAIN_BLOCKS) {
            s->phase = ANA_IDLE;
            s->count = 0;
        }
        break;
    default:
        s->phase = ANA_RETURN;
        s->count = 0;
        s->blocked = 1;
        return ANA_NORMAL;
    }
    return ANA_NO_CHANGE;
}
/* Loader quiet/fault escape: restore route before acknowledgments, keep the
 * digital output muted during recovery, and require a new bypass request. */
static inline enum AnaAction ana_force_normal(AnaState *s)
{
    s->blocked = 1;
    if (s->phase == ANA_ON) {
        s->phase = ANA_RETURN;
        s->count = 0;
        return ANA_NORMAL;
    }
    if (s->phase == ANA_DRAIN) {
        s->phase = ANA_IDLE;
        s->count = 0;
    }
    return ANA_NO_CHANGE;
}
#endif
