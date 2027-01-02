#include "../engine/bundle.c"
static FrostChain state;
/* 2026-12-24 (option A): the reverb workspace right before the ring, as on the pedal
 * (engine/chain.h). */
static struct {
    FrostReverbWorkspace rev;
    FrostDelay ring;
} arena;
typedef char ArenaContiguous
    [(__builtin_offsetof(__typeof__(arena), ring) == sizeof(FrostReverbWorkspace)) ? 1 : -1];
#define delay_workspace arena.ring
#define reverb_workspace arena.rev
static FrostModulation modulation_pool[FROST_MOD_WORKSPACES];
#if defined(_WIN32)
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
API void chain_init(void)
{
    frost_chain_init(&state);
    (void)frost_chain_bind_delay(&state, &delay_workspace);
    (void)frost_chain_bind_modulation(&state, modulation_pool);
    (void)frost_chain_bind_reverb(&state, &reverb_workspace);
}
API int chain_set(unsigned e, unsigned p, float v)
{
    return frost_chain_set(&state, e, p, v);
}
API int chain_enable(unsigned e, unsigned on)
{
    return frost_chain_enable(&state, e, on);
}
API int chain_bypass_policy(unsigned slot, unsigned policy)
{
    return frost_chain_set_bypass_policy(&state, slot, policy);
}
API void chain_process(const float *x, float *y, unsigned n)
{
    frost_chain_process(&state, x, y, n);
}
/* The pedal's block path (64-sample blocks). */
API int chain_process_block(const float *x, float *y, unsigned n)
{
    return frost_chain_process_guarded(&state, x, y, n, 0);
}
API unsigned chain_bytes(void)
{
    return sizeof(state);
}
API unsigned chain_faults(void)
{
    return state.faults;
}
API unsigned chain_suspended(unsigned slot)
{
    return slot < FROST_SLOTS ? state.slots[slot].suspended : 0;
}
API float chain_wet(unsigned slot)
{
    return slot < FROST_SLOTS ? state.slots[slot].wet : 0.0f;
}
API unsigned chain_effect_count(void)
{
    return FROST_EFFECTS;
}
API unsigned chain_workspace_capacity(unsigned group)
{
    switch (group) {
    case 0:
        return FROST_IR_WORKSPACES;
    case 1:
        return FROST_DELAY_WORKSPACES;
    case 2:
        return FROST_MOD_WORKSPACES;
    case 3:
        return FROST_REVERB_WORKSPACES;
    default:
        return 0;
    }
}
API unsigned chain_type_workspace(unsigned type)
{
    return frost_type_workspace(type);
}
API unsigned chain_parameter_flags(unsigned type, unsigned p)
{
    const FrostEffect *d = frost_effect_find(type);
    return d && p < d->parameter_count ? d->parameters[p].flags : 0;
}
API unsigned chain_parameter_count(unsigned type)
{
    const FrostEffect *d = frost_effect_find(type);
    return d ? d->parameter_count : 0;
}
API const char *chain_parameter_name(unsigned type, unsigned p)
{
    const FrostEffect *d = frost_effect_find(type);
    return d && p < d->parameter_count ? d->parameters[p].name : 0;
}
API float chain_parameter_bound(unsigned type, unsigned p, unsigned field)
{
    const FrostEffect *d = frost_effect_find(type);
    const FrostParameter *v;
    if (!d || p >= d->parameter_count) {
        return 0.0f;
    }
    v = &d->parameters[p];
    if (field == 0) {
        return v->minimum;
    }
    if (field == 1) {
        return v->maximum;
    }
    return v->initial;
}
API int chain_configure(const unsigned *types, unsigned count)
{
    return frost_chain_configure(&state, types, count);
}
API int chain_slot_ir(unsigned slot, const float *v, unsigned taps)
{
    return frost_chain_load_ir(&state, slot, v, taps);
}
API int chain_load_ir(const float *coefficients, unsigned taps)
{
    return frost_chain_load_ir(&state, FROST_IR, coefficients, taps);
}
static struct {
    unsigned before;
    FrostIR ir;
    unsigned after;
} guarded_ir;
API void ir_guard_init(void)
{
    guarded_ir.before = 0x12345678;
    guarded_ir.after = 0x87654321;
}
API int ir_load(const float *coefficients, unsigned taps)
{
    return frost_ir_load(&guarded_ir.ir, coefficients, taps);
}
API void ir_process(const float *x, float *y, unsigned count)
{
    unsigned i;
    for (i = 0; i < count; ++i) {
        y[i] = frost_ir_sample(&guarded_ir.ir, x[i]);
    }
}
API void ir_process_pairs(const float *x, float *y, unsigned count)
{
    unsigned i = 0;
    for (; i + 1 < count; i += 2) {
        float a = x[i];
        float b = x[i + 1];
        frost_ir_pair(&guarded_ir.ir, a, b, y + i, y + i + 1);
    }
    if (i < count) {
        y[i] = frost_ir_sample(&guarded_ir.ir, x[i]);
    }
}
/* 25a block kernel: one scalar sample, then a block (as the engine does), or
 * the scalar path when the block does not fit the history tail. */
API void ir_process_block(const float *x, float *y, unsigned count)
{
    if (!count) {
        return;
    }
    y[0] = frost_ir_sample(&guarded_ir.ir, x[0]);
    if (count > 1 && frost_ir_block_fits(&guarded_ir.ir, count - 1)) {
        frost_ir_block(&guarded_ir.ir, x + 1, y + 1, count - 1);
    } else {
        unsigned i;
        for (i = 1; i < count; ++i) {
            y[i] = frost_ir_sample(&guarded_ir.ir, x[i]);
        }
    }
}
API int ir_guard(void)
{
    return guarded_ir.before == 0x12345678 && guarded_ir.after == 0x87654321;
}
/* 2026-12-20: tail delays (engine/metadata.h frost_ring_step, engine/chain.h frost_ring_bind). */
API int chain_ring_admits(const unsigned *types, unsigned n)
{
    unsigned i;
    unsigned st = 0;
    for (i = 0; i < n; ++i) {
        st = frost_ring_step(st, types[i]);
    }
    return (int)frost_ring_admits(st);
}
API int chain_ring_word(unsigned i)
{
    return i < FROST_DELAY_WORDS ? delay_workspace.line.pcm[i] : 0;
}
API void chain_ring_fill(int v, unsigned from, unsigned to)
{
    unsigned i;
    for (i = from; i < to && i < FROST_DELAY_WORDS; ++i) {
        delay_workspace.line.pcm[i] = (int16_t)v;
    }
}
API int chain_ring_count(int v, unsigned from, unsigned to)
{
    unsigned i;
    int n = 0;
    for (i = from; i < to && i < FROST_DELAY_WORDS; ++i) {
        n += delay_workspace.line.pcm[i] == (int16_t)v;
    }
    return n;
}
API unsigned chain_tail_slot(void)
{
    unsigned i;
    if (frost_ring_owner) {
        for (i = 0; i < FROST_SLOTS; ++i) {
            if (frost_ring_tail_ok(state.slots[i].type) &&
                !*(FrostDelay **)(void *)&state.slots[i].state) {
                return i;
            }
        }
    }
    return 255u;
}
API int chain_slot_ring(unsigned slot)
{
    return slot < FROST_SLOTS &&
           *(FrostDelay **)(void *)&state.slots[slot].state == &delay_workspace;
}
API unsigned chain_tail_start(unsigned owner, float q)
{
    return frost_ring_tail_start(owner, q);
}
/* 2026-12-20 (option 2): the chain's ring layout, and whether a DUCKVERB plays from the reverb
 * workspace. */
API unsigned chain_ring_layout(const unsigned *types, unsigned n)
{
    return frost_ring_layout(types, n);
}
API int chain_duck_rev(void)
{
    return frost_duckverb_rev == (int16_t *)(void *)&reverb_workspace;
}
/* 2026-12-24 (delay memory round): where a slot's ring words are: 0 none, 1 the ring's start, 2 the
 * reverb workspace, 3 the ring's last 4,096 words (HAVOC), 4 ANT DELAY's tail in the reverb
 * workspace; 5 anything else; option A: 6 LOFI at the ring's end, 7 PITCHDLY before it (both with
 * their rate after their words). And the frontmost block (engine/metadata.h frost_ring_front) the
 * rule picks for these types. */
API int chain_slot_where(unsigned slot)
{
    const char *r =
        slot < FROST_SLOTS ? *(const char *const *)(const void *)&state.slots[slot].state : 0;
    const char *w = (const char *)(const void *)&delay_workspace;
    const char *v = (const char *)(const void *)&reverb_workspace;
    if (!r) {
        return 0;
    }
    if (r == w) {
        return 1;
    }
    if (r == v) {
        return 2;
    }
    if (r == (const char *)(const void *)(delay_workspace.line.pcm + FROST_RING_WORDS -
                                          FROST_RING_HAVOC_WORDS)) {
        return 3;
    }
    if (r + 2u * FROST_ANTDLY_OFF == v) {
        return 4;
    }
    if (r == (const char *)(const void *)(delay_workspace.line.pcm + FROST_RING_PAIR_LOFI) +
                 FROST_RING_RATE_AFTER) {
        return 6; /* option A: LOFI */
    }
    if (r == (const char *)(const void *)(delay_workspace.line.pcm - FROST_RING_PAIR_BEFORE) +
                 FROST_RING_RATE_AFTER) {
        return 7; /* option A: PITCHDLY */
    }
    return 5;
}
API unsigned chain_ring_front(const unsigned *types, unsigned n)
{
    unsigned i;
    unsigned st = 0;
    for (i = 0; i < n; ++i) {
        st = frost_ring_step(st, types[i]);
    }
    return frost_ring_front(st);
}
API void chain_reverb_fill(int v)
{
    unsigned i;
    int16_t *w = (int16_t *)(void *)&reverb_workspace;
    for (i = 0; i < sizeof(reverb_workspace) / 2u; ++i) {
        w[i] = (int16_t)v;
    }
}
API int chain_reverb_count(int v, unsigned from, unsigned to)
{
    unsigned i;
    int n = 0;
    const int16_t *w = (const int16_t *)(const void *)&reverb_workspace;
    for (i = from; i < to && i < sizeof(reverb_workspace) / 2u; ++i) {
        n += w[i] == (int16_t)v;
    }
    return n;
}
API unsigned chain_reverb_words(void)
{
    return (unsigned)(sizeof(reverb_workspace) / 2u);
}
API unsigned chain_tail_most(unsigned tail, unsigned start)
{
    return frost_ring_tail_most(tail, frost_ring_tail_len(tail, start));
}
API int chain_route(const unsigned *types, const unsigned *order, unsigned pre)
{
    return frost_chain_request_route(&state, types, order, pre);
}
API unsigned chain_transition(void)
{
    return state.transition;
}
