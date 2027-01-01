#ifndef FROST_TUNER_CLIENT_H
#define FROST_TUNER_CLIENT_H
/* Stage 2c tuner, controller side (docs/User%20Guide.md): keeps the DSP tuner state
 * equal to `want` (START/STOP), asks for a new pitch every 20 ms while on, and
 * turns frequency into note / cents against the reference A4. One request per
 * serialized editor pass, like the other clients. */
#include "controller_math.h"
#include "editor_client.h"
#include "firmware/protocol/tuner_wire.h"
#define TUNER_POLL_MS 20u
/* readings without a pitch (about 0.25 s) before the note goes: a fading string has gaps */
#define TUNER_MISSES 8u
typedef struct {
    unsigned want;
    unsigned awaiting;
    unsigned dsp_active;
    unsigned known;
    unsigned retries;
    unsigned op;
    uint32_t seq;
    uint32_t next_poll;
    float freq;
    float clarity;
    /* display state */
    int note;
    int next_note;
    float cents;
    unsigned have;
    unsigned misses;
    unsigned yield;
    uint8_t saved[FROST_TUNER_REQUEST_BYTES];
} FrostTunerClient;
static void tuner_client_init(FrostTunerClient *c, uint32_t now)
{
    c->op = 0;
    c->retries = 0;
    c->known = 0;
    c->dsp_active = 0;
    c->awaiting = 0;
    c->want = 0;
    c->seq = 0;
    c->next_poll = now;
    c->clarity = 0.0f;
    c->freq = 0.0f;
    c->note = 0;
    c->next_note = 0;
    c->cents = 0.0f;
    c->have = 0;
    c->misses = 0;
    c->yield = 0;
}
/* 1 = the tuner takes this pass. After each reading one pass goes to whatever
 * else is waiting: edits made while tuning must not starve. */
static int tuner_client_turn(FrostTunerClient *c, uint32_t now)
{
    if (c->awaiting) {
        return 0;
    }
    if (!c->known || c->want != c->dsp_active) {
        return 1;
    }
    if (!c->want || (int32_t)(now - c->next_poll) < 0) {
        return 0;
    }
    if (c->yield) {
        c->yield = 0;
        return 0;
    }
    return 1;
}
static unsigned tuner_client_next(FrostTunerClient *c, FrostEditor *e, uint8_t *p, uint32_t now)
{
    uint32_t token;
    unsigned i;
    if (c->awaiting) {
        return 0;
    }
    token = editor_token(e);
    if (!token) {
        return 0;
    }
    c->op = !c->known                  ? FROST_TUNER_READ
            : c->want != c->dsp_active ? (c->want ? FROST_TUNER_START : FROST_TUNER_STOP)
                                       : FROST_TUNER_READ;
    editor_header(c->saved, FROST_TUNER_COMMAND, FROST_TUNER_REQUEST_BYTES, token);
    frost_wire_put32(c->saved + 12, c->op);
    for (i = 0; i < FROST_TUNER_REQUEST_BYTES; ++i) {
        p[i] = c->saved[i];
    }
    c->next_poll = now + TUNER_POLL_MS;
    return FROST_TUNER_REQUEST_BYTES;
}
/* Whole cents, as shown. */
static int tuner_cents(const FrostTunerClient *c)
{
    float half = c->cents >= 0.0f ? 0.5f : -0.5f;
    return (int)(c->cents + half);
}
/* Same note: a turn of the peg shows at once and only small wobble is smoothed,
 * more on bass notes, which wobble more. */
static void tuner_client_follow(FrostTunerClient *c, int note, float cents)
{
    float step = cents - c->cents;
    float size = step < 0.0f ? -step : step;
    if (note < 40) {
        size *= 0.5f;
    }
    if (size > 4.0f) {
        c->cents += 0.8f * step;
    } else if (size > 1.5f) {
        c->cents += 0.5f * step;
    } else {
        c->cents += 0.2f * step;
    }
}
static void tuner_client_update(FrostTunerClient *c, unsigned ref_hz)
{
    float n;
    float c_new;
    float half;
    int note;
    int unsure;
    if (c->freq < 20.0f || c->clarity < 0.5f) {
        ++c->misses;
        if (c->misses >= TUNER_MISSES) {
            c->have = 0;
            c->next_note = -1;
        }
        return;
    }
    c->misses = 0;
    n = 12.0f * frost_controller_log2(c->freq / (float)ref_hz) + 69.0f;
    half = n >= 0.0f ? 0.5f : -0.5f; /* rounds to the nearest note */
    note = (int)(n + half);
    c_new = 100.0f * (n - (float)note);
    /* Another note, or an unclear first one (the pick's noise), counts from its second reading. */
    if (c->have) {
        unsure = note != c->note;
    } else {
        unsure = c->clarity < 0.8f;
    }
    if (unsure && note != c->next_note) {
        c->next_note = note;
        return;
    }
    if (!c->have || note != c->note) {
        c->cents = c_new; /* new note: jump */
    } else {
        tuner_client_follow(c, note, c_new);
    }
    c->next_note = note;
    c->note = note;
    c->have = 1;
}
/* 1 = the display changed. A redraw starts again at the top of the screen, so readings that look
 * the same must not cause one. */
static int tuner_client_reply(FrostTunerClient *c, const uint8_t *p, unsigned n, unsigned ref_hz)
{
    union tuner_word {
        uint32_t u;
        float f;
    };
    union tuner_word fq;
    union tuner_word cl;
    uint32_t seq;
    unsigned have = c->have;
    int note = c->note;
    int cents = tuner_cents(c);
    c->awaiting = 0;
    c->yield = 1;
    if (!p || n != FROST_TUNER_REPLY_BYTES || p[0] != 0x4b || p[1] != 0x7f || p[2] != n || p[3] ||
        frost_wire_get32(p + 4) != 1u ||
        frost_wire_get32(p + 8) != frost_wire_get32(c->saved + 8)) {
        return 0;
    }
    c->known = 1;
    c->dsp_active = frost_wire_get32(p + 16);
    seq = frost_wire_get32(p + 20);
    fq.u = frost_wire_get32(p + 24);
    cl.u = frost_wire_get32(p + 28);
    if (c->dsp_active && seq != c->seq) {
        c->seq = seq;
        c->freq = fq.f;
        c->clarity = cl.f;
        tuner_client_update(c, ref_hz);
        return have != c->have || note != c->note || cents != tuner_cents(c);
    }
    return 0;
}
#endif
