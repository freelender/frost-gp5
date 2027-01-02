#ifndef FROST_GLOBAL_EQ_H
#define FROST_GLOBAL_EQ_H
#include "effects/common/eq_section.h"
#include "effects/common/frost_dsp.h"
#include "firmware/protocol/global_wire.h"
/* This fixed-address XIP section is packed in DSP-data. LARGE and VARS have
 * only bytes to spare; no extra resident audio code or effect slot is used. */
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_GLOBAL_EQ_CODE                                                                       \
    __attribute__((section(".frost_global_eq"), noinline, optimize("Os", "fp-contract=off")))
#else
#define FROST_GLOBAL_EQ_CODE
#endif
/* Whether the chain leaves room for it: FROST_SLOT_APPLIED, or why not. */
#ifndef FROST_GLOBAL_EQ_ADMIT
#define FROST_GLOBAL_EQ_ADMIT(on) FROST_SLOT_APPLIED
#endif
typedef struct {
    float current_db[3];
    float current_hz[3];
    float current_q[3];
    float z[3][2];
    float side_z[3][2];
    FrostEqCoefficients band[3];
    FrostGlobalEqBand target[3];
    uint8_t shape[3];
    uint8_t active;
} FrostGlobalEq;
static FrostGlobalEq frost_global_eq;

FROST_GLOBAL_EQ_CODE void frost_global_eq_clear_history(void)
{
    for (unsigned j = 0; j < 3; ++j) {
        frost_global_eq.z[j][1] = 0.0f;
        frost_global_eq.z[j][0] = 0.0f;
        frost_global_eq.side_z[j][1] = 0.0f;
        frost_global_eq.side_z[j][0] = 0.0f;
    }
}

/* Completely flat: no filter/coefficients need to run. Synchronize the
 * inactive settings so the next enable starts at the selected frequency, Q
 * and shape. The charge is released only after processing has stopped. */
FROST_GLOBAL_EQ_CODE static void frost_global_eq_idle(void)
{
    for (unsigned j = 0; j < 3; ++j) {
        const FrostGlobalEqBand b = frost_global_eq.target[j];
        frost_global_eq.current_db[j] = 0.0f;
        frost_global_eq.current_hz[j] = (float)b.hz;
        frost_global_eq.current_q[j] = (float)b.q;
        frost_global_eq.shape[j] = b.shape;
    }
    frost_global_eq_clear_history();
    frost_global_eq.active = 0;
    (void)FROST_GLOBAL_EQ_ADMIT(0);
}

FROST_GLOBAL_EQ_CODE void frost_global_eq_init(void)
{
    for (unsigned j = 0; j < 3; ++j) {
        frost_global_eq.target[j] = frost_global_eq_default(j);
    }
    frost_global_eq_idle();
}

static inline __attribute__((always_inline)) void
frost_global_eq_filter(float *x, unsigned n, float z[3][2], const FrostEqCoefficients *band)
{
    for (unsigned j = 0; j < 3; ++j) {
        const FrostEqCoefficients c = band[j];
        float z0 = z[j][0];
        float z1 = z[j][1];
        for (unsigned i = 0; i < n; ++i) {
            x[i] = frost_eq_section(x[i], &z0, &z1, c.g, c.a, c.m0, c.m1, c.m2);
        }
        z[j][0] = frost_absf(z0) < 1e-20f ? 0.0f : z0;
        z[j][1] = frost_absf(z1) < 1e-20f ? 0.0f : z1;
    }
}

static inline float
frost_global_eq_glide(float current, float target, float tolerance, unsigned *settled)
{
    float d = target - current;
    if (d > -tolerance && d < tolerance) {
        return target;
    }
    *settled = 0;
    return current + 0.25f * d;
}

/* Mid and side share coefficients and keep separate histories. Update
 * coefficients once per audio block while the controls glide. */
FROST_GLOBAL_EQ_CODE int frost_global_eq_block(float *x, unsigned n)
{
    FrostGlobalEq *s = &frost_global_eq;
    if (!n || !s->active) {
        return 1;
    }
    if (s->active == 2u) {
        unsigned settled = 1;
        unsigned flat = 1;
        for (unsigned j = 0; j < 3; ++j) {
            const FrostGlobalEqBand b = s->target[j];
            if (b.shape != s->shape[j]) {
                s->shape[j] = b.shape;
                s->side_z[j][1] = 0.0f;
                s->side_z[j][0] = 0.0f;
                s->z[j][1] = 0.0f;
                s->z[j][0] = 0.0f;
            }
            s->current_db[j] = frost_global_eq_glide(
                s->current_db[j], 0.1f * (float)b.gain_ddb, 0.0001f, &settled);
            s->current_hz[j] =
                frost_global_eq_glide(s->current_hz[j], (float)b.hz, 0.01f, &settled);
            s->current_q[j] = frost_global_eq_glide(s->current_q[j], (float)b.q, 0.001f, &settled);
            if (b.gain_ddb || s->current_db[j] != 0.0f) {
                flat = 0;
            }
            const float db = s->current_db[j];
            const float phase = s->current_hz[j] * (0.5f / FROST_FS);
            const float g = frost_sin01(phase) / frost_sin01(phase + 0.25f);
            const float A = frost_db_to_gain(db * 0.5f);
            const float rootA = b.shape ? frost_db_to_gain(db * 0.25f) : 1.0f;
            s->band[j] = frost_eq_prepare(g, 100.0f / s->current_q[j], A, rootA, b.shape);
        }
        if (flat) {
            frost_global_eq_idle();
            return 1;
        }
        if (settled) {
            s->active = 1u;
        }
    }
    frost_global_eq_filter(x, n, s->z, s->band);
    for (unsigned i = 0; i < n; ++i) {
        if (!(x[i] >= -16.0f && x[i] <= 16.0f)) {
            frost_global_eq_init();
            return 0;
        }
    }
    return 1;
}

FROST_GLOBAL_EQ_CODE void frost_global_eq_side(float *x, unsigned n)
{
    FrostGlobalEq *s = &frost_global_eq;
    if (!s->active) {
        return;
    }
    frost_global_eq_filter(x, n, s->side_z, s->band);
    for (unsigned i = 0; i < n; ++i) {
        if (!(x[i] >= -16.0f && x[i] <= 16.0f)) {
            for (unsigned j = 0; j < 3; ++j) {
                s->side_z[j][1] = 0.0f;
                s->side_z[j][0] = 0.0f;
            }
            x[i] = 0.0f;
        }
    }
}

FROST_GLOBAL_EQ_CODE void frost_global_eq_command(const uint8_t *p, unsigned n, uint8_t *reply)
{
    uint32_t v[6] = {0};
    uint32_t status = FROST_SLOT_BAD_FRAME;
    uint32_t op;
    unsigned i;
    if (p && n >= 12) {
        v[1] = frost_wire_get32(p + 8);
    }
    if (p && n == FROST_GLOBAL_REQUEST_BYTES && p[0] == 0x50 && p[1] == 0x7f && p[2] == n &&
        !p[3]) {
        for (i = 0; i < 6; ++i) {
            v[i] = frost_wire_get32(p + 4 + 4 * i);
        }
        op = v[0] == FROST_GLOBAL_EQ_VERSION ? v[2] & 255u : v[2];
        if (v[0] < 1u || v[0] > FROST_GLOBAL_EQ_VERSION) {
            status = FROST_SLOT_BAD_VERSION;
        } else if (!v[1]) {
            status = FROST_SLOT_BAD_REQUEST_ID;
        } else if (op > FROST_GLOBAL_SET) {
            status = FROST_SLOT_BAD_OPERATION;
        } else {
            status = FROST_SLOT_APPLIED;
            if (op == FROST_GLOBAL_SET) {
                FrostGlobalEqBand target[3];
                for (i = 0; i < 3u; ++i) {
                    if (v[0] == 1u) {
                        int32_t db = (int32_t)v[3u + i];
                        if (db < FROST_GLOBAL_EQ_MIN || db > FROST_GLOBAL_EQ_MAX) {
                            status = FROST_SLOT_BAD_VALUE;
                            break;
                        }
                        target[i] = frost_global_eq.target[i];
                        target[i].gain_ddb = (int8_t)(10 * db);
                    } else {
                        if (!frost_global_eq_unpack(v[3u + i], target + i)) {
                            status = FROST_SLOT_BAD_VALUE;
                            break;
                        }
                        if (v[0] == FROST_GLOBAL_EQ_VERSION) {
                            int8_t gain = (int8_t)p[13u + i];
                            if (!frost_global_eq_gain_valid(gain)) {
                                status = FROST_SLOT_BAD_VALUE;
                                break;
                            }
                            target[i].gain_ddb = gain;
                        }
                    }
                }
                if (status == FROST_SLOT_APPLIED) {
                    /* Current nonzero gain still consumes the full EQ budget
                     * while gliding down to a zero target. Conversely a
                     * frequency/Q/shape edit with all gains zero does not
                     * start processing, so it needs no admission. */
                    unsigned processing = target[0].gain_ddb || target[1].gain_ddb ||
                                          target[2].gain_ddb ||
                                          frost_global_eq.current_db[0] != 0.0f ||
                                          frost_global_eq.current_db[1] != 0.0f ||
                                          frost_global_eq.current_db[2] != 0.0f;
                    if (processing) {
                        status = FROST_GLOBAL_EQ_ADMIT(1);
                    }
                    if (status == FROST_SLOT_APPLIED) {
                        for (i = 0; i < 3u; ++i) {
                            const FrostGlobalEqBand old = frost_global_eq.target[i];
                            if (old.hz == target[i].hz && old.q == target[i].q &&
                                old.shape == target[i].shape &&
                                old.gain_ddb == target[i].gain_ddb) {
                                continue;
                            }
                            frost_global_eq.target[i] = target[i];
                            if (processing) {
                                frost_global_eq.active = 2u;
                            }
                        }
                        if (!processing) {
                            frost_global_eq_idle();
                        }
                    }
                }
            }
        }
    }
    for (i = 0; i < FROST_GLOBAL_REPLY_BYTES; ++i) {
        reply[i] = 0;
    }
    reply[0] = 0x50;
    reply[1] = 0x7f;
    reply[2] = FROST_GLOBAL_REPLY_BYTES;
    frost_wire_put32(reply + 4, v[0] >= 2u && v[0] <= FROST_GLOBAL_EQ_VERSION ? v[0] : 1u);
    frost_wire_put32(reply + 8, v[1]);
    frost_wire_put32(reply + 12, status);
    for (i = 0; i < 3; ++i) {
        const FrostGlobalEqBand band = frost_global_eq.target[i];
        frost_wire_put32(reply + 16 + 4 * i,
                         v[0] >= 2u && v[0] <= FROST_GLOBAL_EQ_VERSION
                             ? frost_global_eq_pack(band)
                             : (uint32_t)(int32_t)(band.gain_ddb / 10));
        if (v[0] == FROST_GLOBAL_EQ_VERSION) {
            reply[28u + i] = (uint8_t)band.gain_ddb;
        }
    }
}
#endif
