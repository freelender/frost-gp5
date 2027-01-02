/* Opt-in GP-5 0.5.1 analog route experiment. Linked against the exact
 * independently rebuilt release ABI only; never used by regular release builds. */
#define FROST_USB_AUDIO 1
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LINE_TEST 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#define FROST_REVERB_INT16 1
#define FROST_DSP_USAGE 1
#define FROST_IR_LINK 1
#define FROST_COMPACT_IR_HISTORY 1
#define FROST_PINNED_LARGE_WORKSPACES 1
#define FROST_LARGE_GAP_CODE 1
#include <stdint.h>
#include <stddef.h>
#include "gp5_dsp.h"
#include "engine/chain.h"
#include "effects/tuner/tuner.h"
#include "line_output.h"
#include "firmware/protocol/global_wire.h"
#include "firmware/protocol/ir_link_wire.h"
extern FrostChain frost_chain;
extern FrostTuner frost_tuner;
extern FrostLineOutput line_output;
extern uint32_t frost_global_mode;
extern uint32_t frost_nam_free[1591];
extern void fw_output_block(
    const int32_t *, const int32_t *, volatile uint32_t *, volatile uint32_t *, uint32_t);
extern void frost_nam_spi_quiet(void);
extern void frost_irl_flash_control(uint32_t);
#define FROST_TUNER_ACTIVE frost_tuner.active
/* Prefix of the pinned NAM link structure; checked against upstream source. */
typedef struct {
    float *hold;
    float usb_direct_gain;
    uint32_t usb_direct_off;
    float gain;
    uint32_t block;
    uint32_t frame_ok;
    uint32_t started;
    uint32_t quiet;
} FrostAnaIrlPrefix;
#define FROST_IRL ((volatile FrostAnaIrlPrefix *)(0x1001E800u + 2u * 1128u))
#define FROST_MEDIA_RECORD ((volatile uint32_t *)0x1001FE00u)
#define FROST_ANA_ADMA 0x40030000u
#ifndef REG
#define REG(a) (*(volatile uint32_t *)(a))
#endif
_Static_assert(sizeof(FrostChain) == 0xc10, "chain ABI differs");
_Static_assert(sizeof(FrostTuner) == 0x50, "tuner ABI differs");
_Static_assert(sizeof(FrostLineOutput) == 0x38, "line output ABI differs");
#include "analog_route_test_integration.h"
