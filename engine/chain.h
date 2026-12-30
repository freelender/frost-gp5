#ifndef FROST_CHAIN_H
#define FROST_CHAIN_H
#include "effect.h"
#include "preset.h"
/* Mono 48 kHz. Caller-owned, no heap. All commands and processing execute
 * on the audio thread at block boundaries; no concurrent setters. */
#define FROST_SLOTS FROST_SLOT_COUNT
#define FROST_IR_WORKSPACES FROST_PRESET_IRS
#define FROST_ROUTE_FADE 128u
enum {
    FROST_ROUTE_IDLE,
    FROST_ROUTE_OUT,
    FROST_ROUTE_IN,
    FROST_ROUTE_COMMIT,
    FROST_ROUTE_QUIET,
    FROST_ROUTE_WARM
};
/* 31y14: with frost_chain_commit_alone set (target firmware), a finished
 * fade-out does not commit inside the same block; the next block is silent,
 * runs no slot, only commits (cold flash code: resets, overlays), then the
 * fade-in starts. Pedal: the commit block reached 586k cycles (213%) after a
 * route change. Default 0 keeps the original semantics. 2026-12-06 (B3): the
 * adapter may defer its commit hook's heavy part (the overlay copy) to bounded
 * steps; the transition then stays in FROST_ROUTE_COMMIT, silent, one step per
 * block, until the last step (engine/chain.c frost_chain_silent_step). */
extern unsigned frost_chain_commit_alone;
/* Optional caller-owned amp boundary. These callbacks must be bounded,
 * nonblocking and allocation-free. NULL means no amp, not a NAM substitute.
 * Pass the same stage/context through all chunks of a stream/transition. */
typedef struct {
    float (*sample)(void *state, float input);
    void (*reset)(void *state);
    void *state;
} FrostAmpStage;
typedef struct {
    FrostInstance slots[FROST_SLOTS];
    FrostIR ir_pool[FROST_IR_WORKSPACES];
    FrostDelay *delay_workspace;
    FrostModulation *modulation_pool;
    FrostReverbWorkspace *reverb_workspace;
    uint32_t faults;
    unsigned started;
    unsigned order[FROST_SLOTS];
    unsigned pre_count;
    unsigned pending_types[FROST_SLOTS];
    unsigned pending_order[FROST_SLOTS];
    unsigned pending_pre_count;
    unsigned transition;
    unsigned fade_position;
    uint32_t recall_token; /* negotiated pre-fade owner; zero for ordinary routes */
    FrostPreset pending_preset;
    unsigned pending_preset_active;
    unsigned pending_policy_slot;
    unsigned pending_policy_value; /* during a route change: NAM LITE slot mask */
} FrostChain;
#define frost_chain_delay_available(s, type) ((s)->delay_workspace)
/* 2026-12-20: tail delays (engine/metadata.h frost_ring_tail_ok, effects/delay/delay.h). After
 * every route or preset commit: with two delay-class blocks on the ring, the tail delay loses its
 * ring pointer (its resident reset then leaves the owner's header alone) and frost_ring_owner
 * points at the owner; alone again, a delay gets the ring back. Option 2: a DUCKVERB that
 * frost_ring_duck_moves takes off the ring loses its ring pointer and plays from the reverb
 * workspace (frost_duckverb_rev); the first DUCKVERB moves. 2026-12-24 (delay memory round): the
 * block frost_ring_front picks plays from the reverb workspace (free with no reverb-class block):
 * that DUCKVERB, ANT DELAY (its ring pointer set so its words [FROST_ANTDLY_OFF, FROST_DELAY_WORDS)
 * are the workspace's first 3,656) or HAVOC (its buffer, the workspace's first 4,096 words); HAVOC
 * on the ring sits at its start, or at its end beside one block that leaves the end free (no tail
 * delay then). A block that changes role or place starts empty (its reset). Admission has already
 * checked the chain. Called from frost_ovl_plan_load (release, dsp-data flash) or the route commit
 * (other builds). bind_slots: the slots whose type is a tail delay (frost_ring_tail_ok), DUCKVERB,
 * ANT DELAY or HAVOC, the only blocks whose ring this changes; the release planner collects them in
 * its scan. 2026-12-24 (option A, frost_ring_front 4): PITCHDLY and LOFI too; side by side, each
 * gets a ring pointer with bit 0 set (effects/delay/ delay.h FROST_RING_RATE_AFTER): LOFI's words
 * are the ring's last 8,192, PITCHDLY's end right before them, 2,506 words into the reverb
 * workspace (its fields included: each reverb-class reset sets what it reads, and no reverb-class
 * block plays beside the pair). Without the reverb workspace right before the ring (a host fixture)
 * PITCHDLY plays dry. */
/* DUCKVERB's and HAVOC's 4,096 int16 words (and ANT DELAY's 3,656) fit the reverb workspace's
 * samples (int16 on the pedal, float on the host), its first member, so they are aligned and never
 * reach the reverb's positions. */
typedef char FrostDuckverbFitsReverb[(sizeof(((FrostReverbWorkspace *)0)->samples) >=
                                          2u * FROST_DUCKVERB_WORDS &&
                                      __builtin_offsetof(FrostReverbWorkspace, samples) == 0u)
                                         ? 1
                                         : -1];
typedef char
    FrostRingPairFits[(FROST_RING_PAIR_LOFI + 8192u == FROST_DELAY_WORDS &&
                       2u * FROST_RING_PAIR_BEFORE <= sizeof(FrostReverbWorkspace) &&
                       FROST_RING_PAIR_BEFORE % 2u == 0u && FROST_RING_PAIR_LOFI % 2u == 0u &&
                       2u * FROST_RING_PAIR_RATE >= sizeof(FrostDelayRate) &&
                       16384u == FROST_PITCHDLY_WORDS && 8192u == FROST_LOFI_WORDS)
                          ? 1
                          : -1];
typedef char FrostHavocFitsReverb[(sizeof(((FrostReverbWorkspace *)0)->samples) >=
                                       2u * FROST_RING_HAVOC_WORDS &&
                                   FROST_DUCKVERB_WORDS >= FROST_DELAY_WORDS - FROST_ANTDLY_OFF)
                                      ? 1
                                      : -1];
static inline __attribute__((always_inline)) unsigned frost_ring_bind_slot(unsigned type)
{
    return frost_ring_tail_ok(type) || type == FROST_DUCKVERB || type == FROST_ANTDLY ||
           type == FROST_HAVOC || type == FROST_PITCHDLY || type == FROST_LOFI;
}
static inline __attribute__((always_inline)) void frost_ring_bind_tails(FrostChain *s,
                                                                        unsigned bind_slots)
{
    unsigned i;
    unsigned owner = FROST_SLOTS;
    unsigned tail = FROST_SLOTS;
    unsigned front = FROST_SLOTS;
    unsigned delays = 0;
    unsigned st = 0;
    unsigned f = 0;
    unsigned pd = 1u;
    const unsigned *was = frost_ring_owner;
    int16_t *rev = (int16_t *)(void *)s->reverb_workspace;
    /* Without such a block, no previous owner and no moved DUCKVERB, there is nothing to bind.
     * A previous owner still needs its role reset if it lost its tail. */
    if (!bind_slots && !was && !frost_duckverb_rev) {
        return;
    }
    if (bind_slots) {
        for (i = 0; i < FROST_SLOTS; ++i) {
            st = frost_ring_step(st, s->slots[i].type);
        }
        f = frost_ring_front(st);
        if (f == FROST_RING_REFUSED || !rev) {
            f = 0;
        }
        /* option A needs the reverb workspace right before the ring (the pedal's LARGE;
         * tools/prepare_gp5.py checks) */
        if (f == 4u && (!s->delay_workspace ||
                        (int16_t *)(void *)((char *)rev + sizeof(FrostReverbWorkspace)) !=
                            s->delay_workspace->line.pcm)) {
            pd = 0;
        }
        if (f > 0u && f < 4u) {
            unsigned want = FROST_HAVOC;
            if (f == 1u) {
                want = FROST_DUCKVERB;
            } else if (f == 2u) {
                want = FROST_ANTDLY;
            }
            for (i = 0; i < FROST_SLOTS; ++i) {
                if (s->slots[i].type == want) {
                    front = i;
                    break;
                }
            }
        }
        for (i = 0; i < FROST_SLOTS; ++i) {
            unsigned t = s->slots[i].type;
            if (!frost_type_is_delay(t) || i == front) {
                continue;
            }
            ++delays;
            if (frost_ring_tail_ok(t) && tail == FROST_SLOTS) {
                tail = i;
            } else {
                owner = i;
            }
        }
    }
    if (delays != 2u || owner == FROST_SLOTS || tail == FROST_SLOTS) {
        tail = FROST_SLOTS;
    }
    frost_ring_owner = 0;
    frost_duckverb_rev = f == 1u && front < FROST_SLOTS ? rev : 0;
    for (i = 0; bind_slots;) {
        if (bind_slots & 1u) {
            FrostInstance *x = &s->slots[i];
            FrostDelay **ring = (FrostDelay **)(void *)&x->state;
            FrostDelay *want;
            const FrostEffect *d = frost_effect_find(x->type);
            if (d) {
                if (x->type == FROST_ANTDLY) {
                    want = i == front
                               ? (FrostDelay *)(uintptr_t)((uintptr_t)rev - 2u * FROST_ANTDLY_OFF)
                               : s->delay_workspace;
                } else if (f == 4u && (x->type == FROST_PITCHDLY || x->type == FROST_LOFI)) {
                    /* option A: words and rate side by side (delay.h) */
                    if (x->type == FROST_LOFI) {
                        want = (FrostDelay *)(void *)((uintptr_t)(s->delay_workspace->line.pcm +
                                                                  FROST_RING_PAIR_LOFI) |
                                                      FROST_RING_RATE_AFTER);
                    } else if (pd) {
                        want = (FrostDelay *)(void *)((uintptr_t)(s->delay_workspace->line.pcm -
                                                                  FROST_RING_PAIR_BEFORE) |
                                                      FROST_RING_RATE_AFTER);
                    } else {
                        want = 0;
                    }
                } else if (x->type == FROST_HAVOC) {
                    /* the ring's end beside one block that leaves it, else its start */
                    if (i == front) {
                        want = (FrostDelay *)(void *)rev;
                    } else if (delays == 2u && tail == FROST_SLOTS && s->delay_workspace) {
                        want = (FrostDelay *)(void *)(s->delay_workspace->line.pcm +
                                                      FROST_RING_WORDS - FROST_RING_HAVOC_WORDS);
                    } else {
                        want = s->delay_workspace;
                    }
                } else {
                    want = i == tail || i == front ? 0 : s->delay_workspace;
                }
                if (*ring != want && (want || *ring)) {
                    *ring = want;
                    d->reset(&x->state);
                }
            }
        }
        ++i;
        bind_slots >>= 1;
    }
    if (tail < FROST_SLOTS) {
        frost_ring_owner = &s->slots[owner].type;
    }
    /* An owner with two kernel parts (CLEARCOAT, VERBITY2) that a tail delay joined or left starts
     * empty too, on every build. */
    if (was != frost_ring_owner) {
        for (i = 0; i < FROST_SLOTS; ++i) {
            FrostInstance *x = &s->slots[i];
            const FrostEffect *d;
            if ((&x->type == was || &x->type == frost_ring_owner) &&
                frost_ring_owner_parts(x->type)) {
                d = frost_effect_find(x->type);
                if (d) {
                    d->reset(&x->state);
                }
            }
        }
    }
}
static inline __attribute__((always_inline)) void frost_ring_bind(FrostChain *s)
{
    unsigned i;
    unsigned tail_slots = 0;
    for (i = 0; i < FROST_SLOTS; ++i) {
        if (frost_ring_bind_slot(s->slots[i].type)) {
            tail_slots |= 1u << i;
        }
    }
    frost_ring_bind_tails(s, tail_slots);
}
/* Contains internal workspace pointers: never memcpy/move an initialized
 * chain. Initialize each chain at its final address. */
void frost_chain_init(FrostChain *s);
/* Cold-only, before delay types are configured. Exclusive caller-owned storage
 * must outlive this chain; hardware places it in GP5_LARGE, not ordinary VARS.
 * NULL disables admission. Init detaches it. No initialized chain copies. */
int frost_chain_bind_delay(FrostChain *s, FrostDelay *workspace);
/* Cold-only, before chorus/flanger configuration. Pool must contain exactly
 * FROST_MOD_WORKSPACES exclusive objects, at final addresses, outliving chain.
 * NULL disables admission; init detaches it. Pool cannot be shared by chains. */
int frost_chain_bind_modulation(FrostChain *s, FrostModulation *pool);
/* 31a, cold-only: attach FFT workspaces to the first count IR workspaces
 * (count 0 detaches all), recomputing spectra and clearing IR histories.
 * Exclusive caller-owned storage at final addresses, outliving the chain;
 * hardware places it in GP5_LARGE. Unbound IRs keep the direct form. */
int frost_chain_bind_ir_fft(FrostChain *s, FrostIRFFT *pool, unsigned count);
/* Cold-only, before reverb configuration; exclusive caller-owned storage at
 * final address, outliving the chain. NULL disables admission; init detaches. */
int frost_chain_bind_reverb(FrostChain *s, FrostReverbWorkspace *workspace);
/* Cold configuration only: rejected after the first nonempty process call.
 * Slots run in ascending order, including duplicate types with separate state.
 * At most two IRs. Cold routes use slot order and put all slots before amp. */
int frost_chain_configure(FrostChain *s, const unsigned *types, unsigned count);
/* Fixed-size arrays: six types and a permutation of slot IDs 0..5.
 * Rejected atomically if invalid/busy. The caller need not retain arrays.
 * Fade out for 128 frames, commit/reset histories at silence, fade in for 128.
 * Unchanged types retain parameters/enable/IR coefficients. New types start
 * at defaults, bypassed; new IRs use identity coefficients. Tails are cut.
 * This engine API does not itself notify a protocol revision; protocol owners
 * must use frost_slots_request_route instead when sharing a protocol state. */
int frost_chain_request_route(FrostChain *s,
                              const unsigned *types,
                              const unsigned *order,
                              unsigned pre_count);
unsigned frost_chain_transition(const FrostChain *s);
/* Control-thread snapshot/recall, serialized with setters/audio. Capture target
 * values/assets/policies, not smoothed values or histories. Caller provides a
 * distinct output object; busy/null rejects before writing. Snapshot may hold
 * private assets, so keep generated captures out of public source.
 * Request validates/copies all fields before scheduling, even for identical
 * settings. At silence it restores all targets/current values/enables/policies
 * and IR coefficients, resets histories, then fades in. No spillover. Caller
 * can release/edit input after acceptance; no pointers retained. */
int frost_chain_capture_preset(const FrostChain *s, FrostPreset *out);
int frost_chain_request_preset(FrostChain *s, const FrostPreset *preset);
/* Legacy IDs 0..3 address gain/gate/EQ/IR in the default layout.
 * Generic callers address slots, not effect types. */
int frost_chain_set(FrostChain *s, unsigned slot, unsigned parameter, float value);
int frost_chain_enable(FrostChain *s, unsigned slot, unsigned enabled);
/* Cold-only slot policy, including empty slots reserved for future types.
 * Configure types first, then policies before the first nonempty process call.
 * Default KEEP preserves original exponential bypass/history behavior.
 * CUT uses a reversible 128-valid-sample ramp, resets at dry and skips sample
 * callbacks while suspended. Parameters still smooth. Live type replacement
 * retains the slot's policy; cold configure resets policies to KEEP.
 * Native presets and0x7f45 carry the policy; this setter remains cold-only. */
int frost_chain_set_bypass_policy(FrostChain *s, unsigned slot, unsigned policy);
/* Live policy change through global route silence/reset. Same-value is a no-op.
 * Retains targets/assets/order/pre boundary. Serialized control owner must fence
 * revisions. Genuine changes cut all histories at silence, not spillover. */
int frost_chain_request_bypass_policy(FrostChain *s, unsigned slot, unsigned policy);
/* Resetting replacement: muted diagnostic/offline use only. */
int frost_chain_load_ir(FrostChain *s, unsigned slot, const float *coefficients, unsigned taps);
int frost_chain_request_ir_bypass(FrostChain *s, unsigned on);
extern unsigned frost_ir_bypass_pending;
#ifdef FROST_IR_LINK
extern unsigned frost_ir_remote;
extern unsigned frost_ir_remote_pending;
extern uint32_t frost_ir_remote_cycles;
extern const float *(*frost_ir_remote_fn)(FrostIR *ir, const float *x);
int frost_chain_request_ir_remote(FrostChain *s, unsigned on);
#endif
/* 31a: same, from 16-bit coefficients q[i]*scale (a baked cabinet table). */
int frost_chain_load_ir_q15(
    FrostChain *s, unsigned slot, const int16_t *q, unsigned taps, float scale);
/* Input and every effect/amp boundary must be finite and within +/-16.
 * A bad frame skips remaining stages, resets all histories, increments the
 * saturating fault counter and outputs silence; transitions still advance.
 * This containment limit is not a unity-level/output headroom guarantee.
 * Exact in-place supported; partial overlap unsupported. Work bounded by
 * count * six slots * registered per-sample cost (IR <= 512 taps). */
void frost_chain_process(FrostChain *s, const float *input, float *output, unsigned count);
void frost_chain_process_with_amp(
    FrostChain *s, const float *input, float *output, unsigned count, const FrostAmpStage *amp);
/* Optional fatal-stream policy: identical valid processing, but the first bad
 * input/stage/amp result resets histories once, counts one saturating fault,
 * silences the ENTIRE block and returns0. No remaining kernels/transitions run.
 * Returns1 on success/empty call. In-place allowed. Caller must stop/recover
 * the stream on0; this function alone does not latch across calls. No heap/IO. */
int frost_chain_process_guarded(
    FrostChain *s, const float *input, float *output, unsigned count, const FrostAmpStage *amp);
#endif
