/* ARM Cortex-M4 bench of every effect type in a one-slot chain (tools/chain_arm_bench.py runs it in
 * the Unicorn emulator). The whole DSP chain is built as the firmware builds it (overlays, LARGE
 * code, int16 reverbs), and each overlay module's sample and block entries are bound where the
 * planner would load them (firmware/dsp/firmware.h FROST_OVL_MODULES and FROST_OVL_BLOCKS,
 * extracted by the runner into chain_arm_bench_ovl.h). 64-sample guarded blocks, as the pedal runs
 * them. Emulator counts, NOT pedal cycles. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#define FROST_REVERB_INT16 1
#include "engine/bundle.c"
#include "chain_arm_bench_ovl.h"
FROST_LARGE_ONLY float frost_ovl_call(void *state, float x, const float *p, unsigned type)
{
    FrostOvlKernel k = frost_ovl_kernel[type];
    return k ? k(state, x, p) : x;
}
#define CB_KERNEL(id, type, fn) frost_ovl_kernel[type] = (FrostOvlKernel)(void *)fn;
#define CB_BLOCK(type, sample, block)                                                              \
    if (frost_ovl_kernel[type])                                                                    \
        frost_ovl_block[type] = (FrostBlockFn)(void *)block;
static void cb_map(void)
{
    unsigned i;
    FROST_OVL_MODULES(CB_KERNEL)
    for (i = FROST_TWIN; i <= FROST_JC120; ++i) {
        frost_ovl_kernel[i] = frost_ovl_kernel[FROST_DELUXE]; /* overlay_plan.h */
    }
    for (i = FROST_RECTIFIER; i <= FROST_5150; ++i) {
        frost_ovl_kernel[i] = frost_ovl_kernel[FROST_JCM800];
    }
    FROST_OVL_BLOCKS(CB_BLOCK)
    frost_amphead_block_kernel = (FrostBlockFn)(void *)frost_amphead_block;
    frost_sl100_block_kernel = (FrostBlockFn)(void *)frost_sl100_block;
}
static FrostChain cb_chain;
static FrostDelay cb_delay;
static FrostModulation cb_mod[FROST_MOD_WORKSPACES];
static FrostReverbWorkspace cb_reverb;
float bench_in[64];
float bench_out[64];
float bench_p[16];
unsigned bench_np;
unsigned bench_rng = 12345u;
unsigned bench_amp_mode;
unsigned bench_blocks;
volatile int bench_ok;
/* One effect type (FROST_EMPTY: none) in slot 0 with bench_p[0..bench_np) as its knobs, switched
 * on. */
void bench_setup(unsigned type)
{
    unsigned t[1];
    unsigned i;
    cb_map();
    frost_chain_init(&cb_chain);
    (void)frost_chain_bind_delay(&cb_chain, &cb_delay);
    (void)frost_chain_bind_modulation(&cb_chain, cb_mod);
    (void)frost_chain_bind_reverb(&cb_chain, &cb_reverb);
    t[0] = type;
    bench_blocks = 0;
    bench_ok = frost_chain_configure(&cb_chain, t, type == FROST_EMPTY ? 0u : 1u);
    for (i = 0; i < bench_np; ++i) {
        (void)frost_chain_set(&cb_chain, 0, i, bench_p[i]);
    }
    if (type != FROST_EMPTY) {
        (void)frost_chain_enable(&cb_chain, 0, 1);
    }
}
/* A chain of n slots: bench_types[i] with bench_cp[i][0..bench_cnp[i]) as its knobs, all switched
 * on (a preset). */
unsigned bench_types[FROST_SLOT_COUNT];
unsigned bench_cnp[FROST_SLOT_COUNT];
float bench_cp[FROST_SLOT_COUNT][16];
void bench_setup_chain(unsigned n)
{
    unsigned i;
    unsigned j;
    cb_map();
    frost_chain_init(&cb_chain);
    (void)frost_chain_bind_delay(&cb_chain, &cb_delay);
    (void)frost_chain_bind_modulation(&cb_chain, cb_mod);
    (void)frost_chain_bind_reverb(&cb_chain, &cb_reverb);
    bench_blocks = 0;
    bench_ok = frost_chain_configure(&cb_chain, bench_types, n);
    for (i = 0; i < n; ++i) {
        for (j = 0; j < bench_cnp[i]; ++j) {
            (void)frost_chain_set(&cb_chain, i, j, bench_cp[i][j]);
        }
        (void)frost_chain_enable(&cb_chain, i, 1);
    }
}
/* White noise: mode 0 at 0.3, 1 at 0.003, 2 loud and near-silent bursts, 3 hot bursts and true
 * silence. */
void bench_fill(unsigned on)
{
    unsigned i;
    float g = 0.3f;
    ++bench_blocks;
    if (bench_amp_mode == 1u) {
        g = 0.003f;
    } else if (bench_amp_mode == 2u) {
        g = ((bench_blocks / 40u) & 1u) ? 0.0005f : 0.4f;
    } else if (bench_amp_mode == 3u) {
        g = ((bench_blocks / 25u) & 1u) ? 0.0f : 1.2f;
    }
    for (i = 0; i < 64u; ++i) {
        bench_rng ^= bench_rng << 13;
        bench_rng ^= bench_rng >> 17;
        bench_rng ^= bench_rng << 5;
        bench_in[i] = (float)(int)(bench_rng >> 8) * (1.0f / 8388608.0f) * (on ? g : 0.0f);
    }
}
void bench_block(void)
{
    bench_ok = frost_chain_process_guarded(&cb_chain, bench_in, bench_out, 64, 0);
}
int main(void)
{
    return 0;
}
void *memset(void *d, int c, unsigned n)
{
    unsigned char *p = d;
    while (n--) {
        *p++ = (unsigned char)c;
    }
    return d;
}
void *memcpy(void *d, const void *s, unsigned n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) {
        *p++ = *q++;
    }
    return d;
}
void *memmove(void *d, const void *s, unsigned n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    if (p < q) {
        while (n--) {
            *p++ = *q++;
        }
    } else {
        p += n;
        q += n;
        while (n--) {
            *--p = *--q;
        }
    }
    return d;
}
