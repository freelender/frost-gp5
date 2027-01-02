/* Experimental independent GP-5 DSP routing helper.
 * Based on observed stock V1.0.6 register transactions, validated only on one GP-5 with the pinned
 * 0.5.1 experimental image. Do not enable in regular releases before broader bench validation.
 * Invoke after platform pin setup, and only in the coordinated transition
 * state machine outside audio callbacks. The processed route is the default.
 * This file makes no hardware access unless the caller supplies real MMIO.
 */
#ifndef FROST_GP5_ANALOG_ROUTE_CANDIDATE_H
#define FROST_GP5_ANALOG_ROUTE_CANDIDATE_H
#include <stdint.h>
#define FROST_GP5_ANA_GPIO_BASE UINT32_C(0x40011000)
#define FROST_GP5_ANA_ROUTE_BIT (UINT32_C(1) << 30)
#define FROST_GP5_ANA_MUX_MASK (UINT32_C(7) << 24)
typedef uint32_t (*FrostGp5AnaRead)(void *ctx, uint32_t addr);
typedef void (*FrostGp5AnaWrite)(void *ctx, uint32_t addr, uint32_t value);
static inline void gp5_ana_route_init(void *ctx, FrostGp5AnaRead read, FrostGp5AnaWrite write)
{
    uint32_t mux = read(ctx, FROST_GP5_ANA_GPIO_BASE + 0x24u);
    write(ctx, FROST_GP5_ANA_GPIO_BASE + 0x24u, mux & ~FROST_GP5_ANA_MUX_MASK);
    uint32_t dir = read(ctx, FROST_GP5_ANA_GPIO_BASE + 0x08u);
    write(ctx, FROST_GP5_ANA_GPIO_BASE + 0x08u, dir | FROST_GP5_ANA_ROUTE_BIT);
    write(ctx, FROST_GP5_ANA_GPIO_BASE + 0x0cu, FROST_GP5_ANA_ROUTE_BIT);
}
static inline void gp5_ana_route_select(void *ctx, FrostGp5AnaWrite write, unsigned analog)
{
    write(ctx, FROST_GP5_ANA_GPIO_BASE + (analog ? 0x10u : 0x0cu), FROST_GP5_ANA_ROUTE_BIT);
}
#endif
