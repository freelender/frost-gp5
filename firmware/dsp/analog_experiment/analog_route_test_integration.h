/* PRIVATE EXPERIMENT. New code in an explicitly appended XFLASH section.
 * Avoid changing existing VARS and LARGE layouts. frost_nam_free is existing
 * reserved, zeroed, otherwise unused workspace in this exact pinned profile. */
#include "analog_route_state.h"
#include "gp5_analog_route_candidate.h"
#include "firmware/protocol/analog_wire.h"
#define ANA_LEASE_BLOCKS 1200u
#define ANA_PREF frost_nam_free[4]
#define ANA_LEASE frost_nam_free[5]
#define ANA_EXTRA __attribute__((section(".frost_ana_extra"), noinline, noipa))
#define ANA_INLINE static inline __attribute__((always_inline))
ANA_INLINE AnaState ana_load(void)
{
    return (AnaState){frost_nam_free[0], frost_nam_free[1], frost_nam_free[2]};
}
ANA_INLINE void ana_save(AnaState s)
{
    frost_nam_free[0] = s.phase;
    frost_nam_free[1] = s.count;
    frost_nam_free[2] = s.blocked;
}
ANA_INLINE void ana_hw_action(enum AnaAction action)
{
    if (action != ANA_NO_CHANGE) {
        REG(GP5_ANA_GPIO_BASE + (action == ANA_SELECT ? 0x10u : 0x0cu)) = GP5_ANA_ROUTE_BIT;
    }
}
ANA_INLINE void ana_boot(void)
{
    REG(GP5_ANA_GPIO_BASE + 0x24u) &= ~GP5_ANA_MUX_MASK;
    REG(GP5_ANA_GPIO_BASE + 0x08u) |= GP5_ANA_ROUTE_BIT;
    REG(GP5_ANA_GPIO_BASE + 0x0cu) = GP5_ANA_ROUTE_BIT;
    ana_save((AnaState){0});
    frost_nam_free[3] = 1u;
}
ANA_INLINE unsigned frost_ana_eligible(void)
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
ANA_EXTRA void frost_ana_render(const int32_t *left,
                                const int32_t *right,
                                volatile uint32_t *out_left,
                                volatile uint32_t *out_right,
                                uint32_t requested)
{
    if (!frost_nam_free[3]) {
        ana_boot(); /* first real muted output block; NOT rehearsal */
    }
    AnaState s = ana_load();
    if (ANA_LEASE) {
        --ANA_LEASE;
    }
    unsigned req = (frost_global_mode & FROST_GLOBAL_BYPASS) != 0 && ANA_PREF == 1u;
    if (req && !ANA_LEASE && (s.phase == ANA_ON || s.phase == ANA_DRAIN)) {
        s.blocked = 1u;
    }
    unsigned want = ana_want(&s, req, frost_ana_eligible() && requested <= 65536u) && ANA_LEASE;
    unsigned mute = ana_mute(&s, want);
    fw_output_block(left, right, out_left, out_right, mute && requested <= 65536u ? 0u : requested);
    want = ana_want(&s, req, frost_ana_eligible() && requested <= 65536u) && ANA_LEASE;
    if (mute) {
        for (unsigned i = 0; i < GP5_BLOCK; ++i) {
            FROST_MEDIA_RECORD[i] = 0u;
        }
    }
    ana_hw_action(ana_step(&s, want, line_output.gain == 0u && !(REG(ADMA + 0x04u) & 0xfu)));
    ana_save(s);
}
ANA_INLINE void ana_inhibit(void)
{
    AnaState s = ana_load();
    ana_hw_action(ana_force_normal(&s));
    ana_save(s);
}
void frost_ana_spi_quiet(void);
ANA_EXTRA void frost_ana_spi_quiet(void)
{
    ana_inhibit();
    frost_nam_spi_quiet();
}
void frost_ana_flash_control(unsigned op);
ANA_EXTRA void frost_ana_flash_control(unsigned op)
{
    if (op == FROST_IRL_FLASH_PAUSE) {
        ana_inhibit();
    }
    frost_irl_flash_control(op);
}

/* The exact baseline's fw_command.constprop.0 ABI takes (command, byte count),
 * with payload at the receiver's fixed buffer +4. All other commands are
 * delegated unchanged; the new command cannot alter presets or global flags. */
extern int original_fw_command(uint32_t cmd, uint32_t n);
extern void original_send_frame(const uint8_t *reply, uint32_t n);
#define ANA_RX ((const uint8_t *)0x20006c04u)
int frost_ana_dispatch(uint32_t cmd, uint32_t n);
ANA_EXTRA int frost_ana_dispatch(uint32_t cmd, uint32_t n)
{
    if (cmd != FROST_ANALOG_COMMAND) {
        return original_fw_command(cmd, n);
    }
    const uint8_t *p = ANA_RX;
    uint32_t status = FROST_SLOT_BAD_FRAME, token = 0;
    if (n >= 12u) {
        token = frost_wire_get32(p + 8);
    }
    if (n == FROST_ANALOG_REQ && p[0] == 0x54u && p[1] == 0x7fu && p[2] == n && !p[3]) {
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
            if (desired != ANA_PREF) {
                if (!desired) {
                    ana_inhibit();
                } else if (frost_global_mode & FROST_GLOBAL_BYPASS) {
                    AnaState s = ana_load();
                    s.blocked = 1;
                    ana_save(s);
                }
                ANA_PREF = desired;
            }
            ANA_LEASE = desired ? ANA_LEASE_BLOCKS : 0u;
            status = FROST_SLOT_APPLIED;
        }
    }
    uint32_t response[8];
    response[0] = 0x00207f54u;
    response[1] = FROST_ANALOG_VERSION;
    response[2] = token;
    response[3] = status;
    response[4] = ANA_PREF;
    response[5] = ana_load().phase == ANA_ON;
    response[6] = 0u;
    response[7] = 0u;
    original_send_frame((const uint8_t *)response, FROST_ANALOG_REPLY);
    return 1;
}
