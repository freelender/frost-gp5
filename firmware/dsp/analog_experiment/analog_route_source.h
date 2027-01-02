/* OPT-IN SOURCE EXPERIMENT. No fixed function/receive-buffer addresses:
 * built only together with the matching controller and EQ-enabled DSP.
 * The normal firmware never defines FROST_ANALOG_SOURCE_EXPERIMENT.
 * The analog route is not electrically qualified on this newer DSP. */
#include "analog_route_state.h"
#include "gp5_analog_route_candidate.h"
#include "firmware/protocol/analog_wire.h"
#define FROST_ANA_LEASE_BLOCKS 1200u
#define FROST_ANA_PREF frost_nam_free[4]
#define FROST_ANA_LEASE frost_nam_free[5]
#if defined(__clang__)
#define FROST_ANA_EXTRA FROST_XCODE_TAIL_APPEND __attribute__((noinline))
#else
#define FROST_ANA_EXTRA FROST_XCODE_TAIL_APPEND __attribute__((noinline, noipa))
#endif
#define FROST_ANA_INLINE static inline __attribute__((always_inline))
FROST_ANA_INLINE FrostAnaState ana_load(void)
{
    return (FrostAnaState){frost_nam_free[0], frost_nam_free[1], frost_nam_free[2]};
}
FROST_ANA_INLINE void ana_save(FrostAnaState s)
{
    frost_nam_free[0] = s.phase;
    frost_nam_free[1] = s.count;
    frost_nam_free[2] = s.blocked;
}
FROST_ANA_INLINE void ana_hw_action(enum FrostAnaAction action)
{
    if (action != FROST_ANA_NO_CHANGE) {
        REG(FROST_GP5_ANA_GPIO_BASE + (action == FROST_ANA_SELECT ? 0x10u : 0x0cu)) =
            FROST_GP5_ANA_ROUTE_BIT;
    }
}
FROST_ANA_INLINE void ana_boot(void)
{
    REG(FROST_GP5_ANA_GPIO_BASE + 0x24u) &= ~FROST_GP5_ANA_MUX_MASK;
    REG(FROST_GP5_ANA_GPIO_BASE + 0x08u) |= FROST_GP5_ANA_ROUTE_BIT;
    REG(FROST_GP5_ANA_GPIO_BASE + 0x0cu) = FROST_GP5_ANA_ROUTE_BIT;
    ana_save((FrostAnaState){0});
    frost_nam_free[3] = 1u;
}
FROST_ANA_INLINE unsigned frost_ana_eligible(void)
{
    return !(frost_global_mode & (1u | FROST_GLOBAL_BALANCED | FROST_GLOBAL_USB_DRY)) &&
           !FROST_TUNER_ACTIVE && !frost_chain.faults && !line_output.flags && !FROST_IRL->quiet &&
           FROST_IRL->frame_ok;
}
void frost_ana_render(const int32_t *left,
                      const int32_t *right,
                      volatile uint32_t *out_left,
                      volatile uint32_t *out_right,
                      uint32_t requested);
FROST_ANA_EXTRA void frost_ana_render(const int32_t *left,
                                      const int32_t *right,
                                      volatile uint32_t *out_left,
                                      volatile uint32_t *out_right,
                                      uint32_t requested)
{
    if (!frost_nam_free[3]) {
        ana_boot(); /* first real muted output block; NOT rehearsal */
    }
    FrostAnaState s = ana_load();
    if (FROST_ANA_LEASE) {
        --FROST_ANA_LEASE;
    }
    unsigned req = (frost_global_mode & FROST_GLOBAL_BYPASS) != 0 && FROST_ANA_PREF == 1u;
    if (req && !FROST_ANA_LEASE && (s.phase == FROST_ANA_ON || s.phase == FROST_ANA_DRAIN)) {
        s.blocked = 1u;
    }
    unsigned want =
        ana_want(&s, req, frost_ana_eligible() && requested <= 65536u) && FROST_ANA_LEASE;
    unsigned mute = ana_mute(&s, want);
    fw_output_block(left, right, out_left, out_right, mute && requested <= 65536u ? 0u : requested);
    want = ana_want(&s, req, frost_ana_eligible() && requested <= 65536u) && FROST_ANA_LEASE;
    if (mute) {
        for (unsigned i = 0; i < GP5_BLOCK; ++i) {
            FROST_MEDIA_RECORD[i] = 0u;
        }
    }
    enum FrostAnaAction action =
        ana_step(&s, want, line_output.gain == 0u && !(REG(0x40030004u) & 0xfu));
    ana_hw_action(action);
    ana_save(s);
}
static FROST_ANA_EXTRA void frost_ana_inhibit(void)
{
    if (frost_nam_free[3]) {
        FrostAnaState s = ana_load();
        enum FrostAnaAction action = ana_force_normal(&s);
        ana_hw_action(action);
        ana_save(s);
    }
}
/* Called from the regular DSP dispatcher, with its actual validated buffer. */
static FROST_ANA_EXTRA int frost_ana_command(const uint8_t *p, uint32_t n)
{
    uint32_t status = FROST_SLOT_BAD_FRAME;
    uint32_t token = 0;
    if (p && n >= 12u) {
        token = frost_wire_get32(p + 8);
    }
    if (p && n == FROST_ANALOG_REQ && p[0] == 0x54u && p[1] == 0x7fu && p[2] == n && !p[3]) {
        if (frost_wire_get32(p + 4) != FROST_ANALOG_VERSION) {
            status = FROST_SLOT_BAD_VERSION;
        } else if (!token) {
            status = FROST_SLOT_BAD_REQUEST_ID;
        } else if (frost_wire_get32(p + 12) != 1u) {
            status = FROST_SLOT_BAD_OPERATION;
        } else if (frost_wire_get32(p + 16) > 1u || frost_wire_get32(p + 20) ||
                   frost_wire_get32(p + 24)) {
            status = FROST_SLOT_BAD_VALUE;
        } else {
            unsigned desired = frost_wire_get32(p + 16);
            if (desired != FROST_ANA_PREF) {
                if (!desired) {
                    frost_ana_inhibit();
                } else if (frost_global_mode & FROST_GLOBAL_BYPASS) {
                    FrostAnaState s = ana_load();
                    s.blocked = 1;
                    ana_save(s);
                }
                FROST_ANA_PREF = desired;
            }
            FROST_ANA_LEASE = desired ? FROST_ANA_LEASE_BLOCKS : 0u;
            status = FROST_SLOT_APPLIED;
        }
    }
    uint32_t response[8];
    response[0] = 0x00207f54u;
    response[1] = FROST_ANALOG_VERSION;
    response[2] = token;
    response[3] = status;
    response[4] = FROST_ANA_PREF;
    response[5] = ana_load().phase == FROST_ANA_ON;
    response[6] = 0u;
    response[7] = 0u;
    gp5_reply((const uint8_t *)response, FROST_ANALOG_REPLY);
    return 1;
}
