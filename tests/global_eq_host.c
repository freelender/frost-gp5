#include "../effects/common/frost_dsp.c"
#include "../firmware/protocol/slot_wire.h"
static unsigned charge;
static unsigned eq_admit(unsigned on)
{
    charge = !!on;
    return FROST_SLOT_APPLIED;
}
#define FROST_GLOBAL_EQ_ADMIT(on) eq_admit(on)
#include "../firmware/dsp/global_eq.h"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
API void eq_init(void)
{
    frost_global_eq_init();
}
API void eq_command(const uint8_t *q, unsigned n, uint8_t *reply)
{
    frost_global_eq_command(q, n, reply);
}
API int eq_process(float *x, unsigned n)
{
    unsigned i;
    for (i = 0; i < n; i += 64) {
        unsigned m = n - i < 64 ? n - i : 64;
        if (!frost_global_eq_block(x + i, m)) {
            return 0;
        }
    }
    return 1;
}
API unsigned eq_active(void)
{
    return frost_global_eq.active;
}
API unsigned eq_state_bytes(void)
{
    return sizeof(FrostGlobalEq);
}
API unsigned eq_charge(void)
{
    return charge;
}
API float eq_hz(unsigned i)
{
    return frost_global_eq.current_hz[i];
}
API float eq_q(unsigned i)
{
    return frost_global_eq.current_q[i];
}
API unsigned eq_shape(unsigned i)
{
    return frost_global_eq.shape[i];
}
API void eq_side(float *x, unsigned n)
{
    frost_global_eq_side(x, n);
}
