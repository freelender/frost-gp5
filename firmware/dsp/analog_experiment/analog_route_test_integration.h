/* PRIVATE EXPERIMENT. New code in an explicitly appended XFLASH section.
 * Avoid changing existing VARS and LARGE layouts. frost_nam_free is existing
 * reserved, zeroed, otherwise unused workspace in this exact pinned profile. */
#include "analog_route_state.h"
#include "gp5_analog_route_candidate.h"
#include "firmware/protocol/analog_wire.h"
#define FROST_ANA_LEASE_BLOCKS 1200u
#define FROST_ANA_PREF frost_nam_free[4]
#define FROST_ANA_LEASE frost_nam_free[5]
#define FROST_ANA_EXTRA __attribute__((section(".frost_ana_extra"), noinline, noipa))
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
        ana_step(&s, want, line_output.gain == 0u && !(REG(FROST_ANA_ADMA + 0x04u) & 0xfu));
    ana_hw_action(action);
    ana_save(s);
}
FROST_ANA_INLINE void ana_inhibit(void)
{
    FrostAnaState s = ana_load();
    enum FrostAnaAction action = ana_force_normal(&s);
    ana_hw_action(action);
    ana_save(s);
}
void frost_ana_spi_quiet(void);
FROST_ANA_EXTRA void frost_ana_spi_quiet(void)
{
    ana_inhibit();
    frost_nam_spi_quiet();
}
void frost_ana_flash_control(unsigned op);
FROST_ANA_EXTRA void frost_ana_flash_control(unsigned op)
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
#define FROST_ANA_RX ((const uint8_t *)0x20006c04u)
int frost_ana_dispatch(uint32_t cmd, uint32_t n);
FROST_ANA_EXTRA int frost_ana_dispatch(uint32_t cmd, uint32_t n)
{
    if (cmd != FROST_ANALOG_COMMAND) {
        return original_fw_command(cmd, n);
    }
    const uint8_t *p = FROST_ANA_RX;
    uint32_t status = FROST_SLOT_BAD_FRAME;
    uint32_t token = 0;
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
            if (desired != FROST_ANA_PREF) {
                if (!desired) {
                    ana_inhibit();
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
    original_send_frame((const uint8_t *)response, FROST_ANALOG_REPLY);
    return 1;
}
