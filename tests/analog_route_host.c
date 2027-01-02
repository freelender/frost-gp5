/* Pure state machine test, deliberately no GPIO/audio hardware. */
#include "../firmware/dsp/analog_experiment/analog_route_state.h"
static FrostAnaState state;
void ar_reset(void)
{
    state = (FrostAnaState){0};
}
unsigned ar_want(unsigned request, unsigned eligible)
{
    return ana_want(&state, request, eligible);
}
unsigned ar_step(unsigned want, unsigned silent)
{
    return ana_step(&state, want, silent);
}
unsigned ar_force(void)
{
    return ana_force_normal(&state);
}
unsigned ar_phase(void)
{
    return state.phase;
}
unsigned ar_blocked(void)
{
    return state.blocked;
}
unsigned ar_mute(unsigned want)
{
    return ana_mute(&state, want);
}
