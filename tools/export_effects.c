#define _CRT_SECURE_NO_WARNINGS 1
/* Writes web/effects-48k.json from the firmware's own control catalog (the same
 * names, ranges, steps and labels the pedal screen uses) and its DSP load table
 * (engine/load_budget.h): "dsp" holds the block deadline, the empty chain's cost and
 * the admission limit in cycles; an effect's "load" is what the pedal counts when it is
 * added, "loadBy" the cost for each position of its QUALITY / MODE.
 * "rooms" says how many effects of each workspace class fit at once (metadata.h: none, IR, delay,
 * modulation, reverb) and an effect's "room" is its class. "ringTail" marks ANT DELAY, which takes
 * the delay ring's tail, and "leavesTail" the delay-class effects that leave it free (it may join
 * one of them). "tailDelay" marks the delays that can run in the ring's free end beside one
 * "tailOwner" (2026-12-20, metadata.h frost_ring_step); "duckMoves" marks DUCKVERB, which may play
 * from the reverb workspace instead (metadata.h frost_ring_duck_moves); "ringHavoc", "leavesEnd"
 * and "ringRoom" (2026-12-24) the rest of metadata.h frost_ring_front's rule; "ringPair" 1
 * PITCHDLY, 2 LOFI (option A: the two side by side, front 4; the top-level "ringPair" marks a
 * firmware with it). Built and run by tools/export_effects.py. */
#define FROST_MOD_WORKSPACES 3u /* as the release build (--ir-link) */
#include <stdint.h>
#include <stdio.h>
#include "../engine/control_catalog.h"
#include "../engine/graphic_eq.h"
#include "../engine/chain.h"
#include "../engine/load_budget.h"
#define BLOCK_CYCLES 255808u /* 64 samples at 48 kHz */
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
static void str(FILE *f, const char *s)
{
    fputc('"', f);
    for (; s && *s; ++s) {
        if (*s == '"' || *s == '\\') {
            fputc('\\', f);
        }
        fputc(*s, f);
    }
    fputc('"', f);
}
static void graphic(FILE *f,
                    unsigned count,
                    unsigned level,
                    unsigned instr,
                    unsigned range,
                    const float (*guitar)[2],
                    const float (*bass)[2])
{
    fprintf(f, ", \"eq_range\": %u, \"eq_level\": %u", range, level);
    if (bass) {
        fprintf(f, ", \"eq_instr\": %u", instr);
    }
    for (unsigned mode = 0; mode < (bass ? 2u : 1u); ++mode) {
        const float(*bands)[2] = mode ? bass : guitar;
        fprintf(f, ", \"%s\": [", mode ? "eq_bass_bands" : "eq_bands");
        for (unsigned i = 0; i < count; ++i) {
            fprintf(f, "%s[%g, %.9g, 0]", i ? ", " : "", bands[i][0], 1.0f / bands[i][1]);
        }
        fputc(']', f);
    }
}
#define FROST_GRAPHIC_EXPORT_BAND(hz, g, k, label) {hz, k},
#define FROST_GRAPHIC_EXPORT(n, level, instr, range)                                               \
    graphic(f,                                                                                     \
            n,                                                                                     \
            level,                                                                                 \
            instr,                                                                                 \
            range,                                                                                 \
            (const float[][2]){FROST_GE##n##_GTR(FROST_GRAPHIC_EXPORT_BAND)},                      \
            (const float[][2]){FROST_GE##n##_BASS(FROST_GRAPHIC_EXPORT_BAND)})
API int export_effects(const char *path)
{
    FILE *f = fopen(path, "w");
    unsigned t;
    unsigned p;
    unsigned k;
    unsigned c;
    if (!f) {
        return 0;
    }
    fprintf(f, "{\n \"categories\": [");
    for (c = 0; c < FROST_CATEGORIES; ++c) {
        if (c) {
            fputc(',', f);
        }
        str(f, frost_category_names[c]);
    }
    fprintf(f, "],\n \"colors\": [");
    for (c = 0; c < FROST_CATEGORIES; ++c) {
        fprintf(f, "%s\"#%06lX\"", c ? "," : "", frost_category_rgb[c]);
    }
    fprintf(f, "],\n \"picker\": [");
    for (c = 0; c < FROST_CATEGORIES; ++c) {
        fprintf(f, "%s[", c ? "," : "");
        for (k = frost_picker_start[c]; k < frost_picker_start[c + 1]; ++k) {
            fprintf(
                f, "%s%u", k > frost_picker_start[c] ? "," : "", (unsigned)frost_picker_types[k]);
        }
        fputc(']', f);
    }
    fprintf(f,
            "],\n \"dsp\": {\"block\": %u, \"base\": %lu, \"limit\": %lu},\n \"rooms\": [0, %u, "
            "%u, %u, %u],\n \"ringFront\": 1,\n \"ringPair\": 1,\n \"effects\": {\n",
            BLOCK_CYCLES,
            (unsigned long)FROST_LOAD_BASE_CYCLES,
            (unsigned long)FROST_LOAD_BUDGET_CYCLES,
            (unsigned)FROST_IR_WORKSPACES,
            (unsigned)FROST_DELAY_WORKSPACES,
            (unsigned)FROST_MOD_WORKSPACES,
            (unsigned)FROST_REVERB_WORKSPACES);
    for (t = 0; t < FROST_EFFECTS; ++t) {
        const FrostControlEffect *e = &frost_control_effects[t];
        fprintf(f, "  \"%u\": {\"short\": ", t);
        str(f, e->short_name);
        fprintf(f, ", \"name\": ");
        str(f, e->name);
        fprintf(f,
                ", \"category\": %u, \"load\": %lu",
                frost_type_category(t),
                (unsigned long)frost_load_cost[t]);
        if (frost_type_workspace(t)) {
            fprintf(f, ", \"room\": %u", frost_type_workspace(t));
        }
        if (t == FROST_ANTDLY) {
            fprintf(f, ", \"ringTail\": true"); /* ANT DELAY: the delay ring's tail (metadata.h
                                                   frost_antdly_step) */
        } else if (frost_antdly_partner_ok(t)) {
            fprintf(f, ", \"leavesTail\": true");
        }
        if (frost_ring_tail_ok(t)) {
            fprintf(f, ", \"tailDelay\": true"); /* 2026-12-20: runs in the ring's free end beside
                                                    an owner */
        } else if (frost_ring_owner_ok(t)) {
            fprintf(f, ", \"tailOwner\": true"); /* leaves room for a tail delay (metadata.h
                                                    frost_ring_step) */
        }
        if (t == FROST_DUCKVERB) {
            fprintf(f, ", \"duckMoves\": true"); /* 2026-12-20 (option 2): may play from the reverb
                                                    workspace (metadata.h frost_ring_duck_moves) */
        }
        /* 2026-12-24 (delay memory round): HAVOC's 4,096 words go to the ring's start, its end or
         * the reverb workspace; "leavesEnd" marks the blocks that leave the ring's last 4,096 words
         * to it; "ringRoom" is an owner's room word as numbers (metadata.h frost_ring_room): the
         * first ring word a tail delay may use with QUALITY at 0 and at 1, and that QUALITY
         * parameter (7: none), so the website reads the firmware's own room. */
        if (t == FROST_HAVOC) {
            fprintf(f, ", \"ringHavoc\": true");
        }
        if (t == FROST_PITCHDLY || t == FROST_LOFI) {
            fprintf(f,
                    ", \"ringPair\": %u",
                    t == FROST_PITCHDLY ? 1u : 2u); /* option A (frost_ring_front 4) */
        }
        if (frost_ring_leaves_end(t)) {
            fprintf(f, ", \"leavesEnd\": true");
        }
        if (frost_ring_owner_ok(t)) {
            unsigned r = frost_ring_room(t);
            fprintf(f,
                    ", \"ringRoom\": [%u, %u, %u]",
                    frost_ring_room_start(r, 0.0f),
                    frost_ring_room_start(r, 1.0f),
                    r >> 28);
        }
        p = frost_load_mode_param(t);
        if (p < e->count && e->p[p].labels) {
            fprintf(f, ", \"loadBy\": {\"param\": %u, \"costs\": [", p);
            for (k = 0; k <= (unsigned)(e->p[p].maximum - e->p[p].minimum); ++k) {
                fprintf(f,
                        "%s%lu",
                        k ? ", " : "",
                        100ul * (unsigned long)frost_load_mode_cost(
                                    t, k)); /* hundreds of cycles -> cycles, like "load" */
            }
            fprintf(f, "]}");
        }
        /* NAM: `shaped` cycles once a control in `flat` leaves its [parameter, low, high]
         * (load_budget.h frost_load_nam_mode); `offDsp`: the model and the cab play on the
         * controller, which the DSP's percent does not count. */
        if (t == FROST_NAM) {
            fprintf(f,
                    ", \"shaped\": %lu, \"flat\": [[3, 0, 0], [4, 0, 0], [5, 0, 0], [7, 0, 19], "
                    "[8, 19999, 20000]], \"offDsp\": true",
                    100ul * (unsigned long)frost_load_mode_cost(t, 1u));
        }
        const unsigned peq = frost_peq_count(t);
        if (peq) {
            fprintf(f, ", \"peq_bands\": %u", peq);
        }
        if (frost_graphic_alias(t) != t) {
            fprintf(f, ", \"alias\": %u", frost_graphic_alias(t));
        }
        if (t == FROST_CALI_EQ) {
            FROST_GRAPHIC_EXPORT(5, 5, 6, FROST_GE5_RESPONSE_RANGE);
        }
        if (t == FROST_BASSEQ) { /* shape 3: a bell whose poles stay the same at every gain */
            const float(*b)[2] = (const float[][2]){FROST_GE7_BASSEQ(FROST_GRAPHIC_EXPORT_BAND)};
            fputs(", \"eq_range\": 60, \"eq_level\": 0, \"eq_bands\": [", f);
            for (k = 0; k < 7u; ++k) {
                fprintf(f, "%s[%g, %.9g, 3]", k ? ", " : "", b[k][0], 1.0f / b[k][1]);
            }
            fputc(']', f);
        }
        if (t == FROST_EQ) {
            FROST_GRAPHIC_EXPORT(3, 1, 0, 36);
        }
        if (t == FROST_GE9) {
            fputs(", \"eq_range\": 48, \"eq_level\": 0, \"eq_bands\": [[62.5, 1.030634417, 0], "
                  "[125, 1.030597445, 0], [250, 1.030449563, 0], [500, 1.029858141, 0], [1000, "
                  "1.027494163, 0], [2000, 1.01806552, 0], [4000, 0.980783506, 0], [8000, "
                  "0.838334074, 0], [16000, 0.707106781, 2]]",
                  f);
        }
        if (t == FROST_GE5) {
            FROST_GRAPHIC_EXPORT(5, 1, 0, FROST_GE5_RESPONSE_RANGE);
        }
        if (t == FROST_GE7) {
            FROST_GRAPHIC_EXPORT(7, 1, 0, FROST_GE7_RESPONSE_RANGE);
        }
        fprintf(f, ", \"params\": [");
        for (p = 0; p < e->count; ++p) {
            const FrostControlParameter *q = &e->p[p];
            fprintf(f, "%s{\"name\": ", p ? ", " : "");
            str(f, q->name);
            fprintf(f, ", \"unit\": ");
            str(f, q->unit);
            fprintf(f,
                    ", \"min\": %d, \"max\": %d, \"step\": %d, \"initial\": %d, \"scale\": %d",
                    q->minimum,
                    q->maximum,
                    q->step,
                    q->initial,
                    q->scale);
            if (q->labels) {
                fprintf(f, ", \"labels\": [");
                for (k = 0; k <= (unsigned)(q->maximum - q->minimum); ++k) {
                    if (k) {
                        fputc(',', f);
                    }
                    str(f, q->labels[k]);
                }
                fputc(']', f);
            }
            fputc('}', f);
        }
        fprintf(f, "]}%s\n", t + 1 < FROST_EFFECTS ? "," : "");
    }
    fprintf(f, " }\n}\n");
    fclose(f);
    return 1;
}
