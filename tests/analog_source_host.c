/* The opt-in source wrapper against a simulated audio route and MMIO.
 * This is a protocol/state test, not electrical or timing qualification. */
#include <stdint.h>
#include <string.h>
#include "../firmware/protocol/global_wire.h"
#define FROST_XCODE_TAIL_APPEND
#define GP5_BLOCK 64u
static uint32_t frost_nam_free[1591];
static uint32_t gpio[16];
static uint32_t dma_flags;
static uint32_t record[GP5_BLOCK];
static uint32_t frost_global_mode;
static uint32_t requested_level;
static uint32_t reply_words[8];
static struct {
    unsigned faults;
} frost_chain;
static struct {
    unsigned gain;
    unsigned flags;
} line_output;
static struct {
    unsigned quiet;
    unsigned frame_ok;
} irl;
static unsigned tuner_active;
#define FROST_TUNER_ACTIVE tuner_active
#define FROST_IRL (&irl)
#define FROST_MEDIA_RECORD record
static uint32_t *mock_reg(uint32_t addr)
{
    return addr == 0x40030004u ? &dma_flags : &gpio[(addr - 0x40011000u) / 4u];
}
#define REG(addr) (*mock_reg(addr))
static void fw_output_block(const int32_t *left,
                            const int32_t *right,
                            volatile uint32_t *out_left,
                            volatile uint32_t *out_right,
                            uint32_t requested)
{
    (void)left;
    (void)right;
    (void)out_left;
    (void)out_right;
    requested_level = requested;
    line_output.gain = requested;
}
static void gp5_reply(const uint8_t *p, unsigned n)
{
    if (n == sizeof reply_words) {
        memcpy(reply_words, p, n);
    }
}
#include "../firmware/dsp/analog_experiment/analog_route_source.h"

void ana_source_reset(void);
void ana_source_reset(void)
{
    memset(frost_nam_free, 0, sizeof frost_nam_free);
    memset(gpio, 0, sizeof gpio);
    memset(reply_words, 0, sizeof reply_words);
    irl.quiet = 0;
    tuner_active = 0;
    line_output.gain = 0;
    line_output.flags = 0;
    frost_chain.faults = 0;
    dma_flags = 0;
    requested_level = 0;
    frost_global_mode = 0;
    irl.frame_ok = 1;
}
void ana_source_pref(unsigned version, unsigned token, unsigned value, unsigned reserved);
void ana_source_pref(unsigned version, unsigned token, unsigned value, unsigned reserved)
{
    uint32_t req[7] = {FROST_ANALOG_COMMAND | (28u << 16), version, token, 1u, value, reserved, 0u};
    frost_ana_command((const uint8_t *)req, sizeof req);
}
unsigned ana_source_reply(unsigned i);
unsigned ana_source_reply(unsigned i)
{
    return i < 8u ? reply_words[i] : 0u;
}
void ana_source_run(unsigned mode, unsigned tuner, unsigned link_ok, unsigned fault, unsigned n);
void ana_source_run(unsigned mode, unsigned tuner, unsigned link_ok, unsigned fault, unsigned n)
{
    int32_t x[GP5_BLOCK] = {0};
    uint32_t y[GP5_BLOCK] = {0};
    frost_global_mode = mode;
    tuner_active = tuner;
    irl.frame_ok = link_ok;
    frost_chain.faults = fault;
    while (n) {
        --n;
        frost_ana_render(x, x, y, y, 65536u);
    }
}
unsigned ana_source_gpio(unsigned i);
unsigned ana_source_gpio(unsigned i)
{
    return i < 16u ? gpio[i] : 0;
}
unsigned ana_source_phase(void);
unsigned ana_source_phase(void)
{
    return ana_load().phase;
}
unsigned ana_source_level(void);
unsigned ana_source_level(void)
{
    return requested_level;
}
void ana_source_quiet(void);
void ana_source_quiet(void)
{
    frost_ana_inhibit();
}
