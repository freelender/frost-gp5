/* The controller's screens and the DSP's admission in one program, driven by knob, press and
 * footswitch. */
#include <stdio.h>
#include <string.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;
static const char *dir;
static unsigned shot;
static void check(const char *w, int ok)
{
    printf("%-62s %s\n", w, ok ? "ok" : "FAIL");
    bad |= !ok;
}
static void settle(void)
{
    unsigned i;
    unsigned k = 0;
    for (i = 0; i < 600 && k < 4; ++i) {
        ge_pump(1);
        (void)ge_paint();
        k = ge_ready() ? k + 1 : 0;
    }
    if (k < 4) {
        printf("not idle\n");
        bad = 1;
    }
}
static void snap(const char *name)
{
    char p[400];
    (void)ge_paint();
    snprintf(p, sizeof p, "%s/%02u-%s.ppm", dir, shot++, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6 160 80 255\n");
    for (unsigned i = 0; i < 12800; ++i) {
        unsigned v = pixels[i];
        uint8_t c[3] = {(uint8_t)((v >> 11) * 255 / 31),
                        (uint8_t)(((v >> 5) & 63) * 255 / 63),
                        (uint8_t)((v & 31) * 255 / 31)};
        fwrite(c, 1, 3, f);
    }
    fclose(f);
    if (bad_blit) {
        printf("drew outside the screen at %s\n", name);
        bad = 1;
    }
}
static void back(void)
{
    for (int i = 0; i < 6 && ge_view() != 0; ++i) {
        ge_foot();
    }
}
static void slot(unsigned s)
{
    back();
    for (int i = 0; i < 24 && ge_selected() != s; ++i) {
        ge_turn(1);
    }
    check("block selectable", ge_selected() == s);
}
/* what a press on the picker's row for this effect does */
static void put(unsigned s, unsigned type)
{
    slot(s);
    settle();
    ge_press();
    settle();
    ge_press();
    settle(); /* block menu -> picker */
    for (unsigned c = 0; c < FROST_CATEGORIES; ++c) {
        for (unsigned i = 0; i < picker_count(c); ++i) {
            if (picker_type(c, i) == type) {
                pick_category = c;
                pick_model = i;
                view = TYPE_MODEL;
                ++generation;
            }
        }
    }
    (void)ge_paint();
    ge_press();
    settle();
}
/* CAB 42 as the website stores it: the last record of the file ir-13 */
static void put_last_cab(void)
{
    const unsigned bytes = 3u * FROST_IR_RECORD_BYTES;
    uint8_t *h = host_files + 20 * 4096u;
    uint8_t *r = h + 64 + 2u * FROST_IR_RECORD_BYTES;
    union {
        float f;
        uint32_t u;
    } s = {1.0f / 32768.0f};
    memset(h, 0, 64 + bytes);
    strcpy((char *)r, "LAST CAB");
    frost_wire_put32(r + 16, s.u);
    r[20 + 41] = 64;
    frost_wire_put32(r + 1044, store_crc_ram(r, 1044));
    frost_wire_put32(h, FROST_FILE_MAGIC);
    frost_wire_put32(h + 4, 1);
    frost_wire_put32(h + 8, FROST_IR_FIRM);
    frost_wire_put32(h + 12, bytes);
    frost_wire_put32(h + 16, store_crc_ram(h + 64, bytes));
    h[20] = 1;
    strcpy((char *)h + 24, "ir-13");
    frost_wire_put32(h + 56, store_crc_ram(h, 56));
    ++files_epoch;
}
int main(int c, char **v)
{
    (void)c;
    FILE *h = fopen(v[1], "rb");
    ts_capn = (unsigned)fread(ts_cap, 1, sizeof ts_cap, h);
    fclose(h);
    dir = v[3];
    static uint8_t before[sizeof host_files];
    ge_init();
    host_load_budget = 211000u;
    put_last_cab();
    memcpy(before, host_files, sizeof before);
    host_flash_ops = 0;
    settle();
    settle();
    check("starts with a NAM and an IR block",
          ge_type(0) == FROST_NAM && ge_type(1) == FROST_IR && ge_type(2) == FROST_EMPTY);
    check("both are on at power-up, on the DSP too",
          editor.desired_enabled[0] && editor.enabled[0] &&
              frost_chain.slots[0].wet_target == 1.0f && editor.enabled[1] &&
              frost_chain.slots[1].wet_target == 1.0f);
    snap("start");
    slot(0);
    ge_press();
    settle();
    snap("nam-block");
    {
        const FrostControlEffect *e = frost_control_find(FROST_NAM);
        unsigned r;
        unsigned p;
        unsigned seen = 0;
        unsigned cabs = 0;
        for (r = 0; r < row_total(e); ++r) {
            p = 99;
            if (row_kind(e, r, &p) == ROW_PARAM) {
                seen |= 1u << p;
            }
            cabs += row_kind(e, r, &p) == ROW_CAB;
        }
        check("the NAM has MODEL, GAIN, LEVEL and the tone, no cab",
              !ir_cabs[0] && seen == 0x3fu && !cabs && row_total(e) == 11u);
    }
    ge_turn(1);
    snap("nam-model");
    ge_press();
    settle();
    check("model list opens", view == NAM_LIST && list_total() == 57);
    {
        char n[24];
        check("  its first row is no capture", pick_row(0, 0, n) == 1 && !strcmp(n, "00 NONE"));
    }
    snap("nam-models");
    ge_turn(1);
    snap("nam-models-1");
    ge_press();
    settle();
    check("model 1 chosen", nam_model_wanted == 1 && ge_value(0, 0) == 1);
    snap("nam-model-1");
    ge_turn(1);
    snap("nam-gain");
    ge_turn(1);
    snap("nam-level");
    ge_turn(1);
    snap("nam-bass");
    slot(1);
    ge_press();
    settle();
    ge_turn(1);
    snap("ir-block");
    ge_press();
    settle();
    check("cab list opens: built in, 42 IR files", view == IR_LIST && list_total() == 44);
    snap("ir-cabs");
    ge_turn(41);
    ge_press();
    settle();
    check("an empty one is refused", !ir_cabs[1] && view == IR_LIST);
    ge_turn(1);
    snap("ir-cabs-42");
    ge_press();
    settle();
    check("the last one chosen", ir_cabs[1] == 42 && view == PARAMETERS);
    snap("ir-cab-42");
    /* a NAM that still has a cab of its own (a full old preset) */
    slot(1);
    put(1, FROST_EMPTY);
    slot(0);
    ge_press();
    settle();
    ir_cabs[0] = 1;
    ++generation;
    {
        const FrostControlEffect *e = frost_control_find(FROST_NAM);
        unsigned char was = ir_cabs[0];
        unsigned r;
        unsigned p;
        unsigned seen = 0;
        for (r = 0; r < row_total(e); ++r) {
            p = 99;
            if (row_kind(e, r, &p) == ROW_PARAM) {
                seen |= 1u << p;
            }
        }
        check("with a cab every knob has its row", seen == 0x1ffu);
        ir_cabs[0] = 0;
        seen = 0;
        for (r = 0; r < row_total(e); ++r) {
            p = 99;
            if (row_kind(e, r, &p) == ROW_PARAM) {
                seen |= 1u << p;
            }
        }
        check("without a cab its three knobs are gone", seen == 0x3fu && row_total(e) == 11u);
        snap("nam-nocab");
        ir_cabs[0] = was;
    }
    check("a new IR block takes the NAM's own cab over", ir_cabs[0] == 1);
    put(1, FROST_IR);
    check("  as the same built-in cab", ge_type(1) == FROST_IR && !ir_cabs[1] && !ir_cabs[0]);
    put(2, FROST_IR);
    check("a second IR block is refused with a reason", ge_type(2) != FROST_IR && popup_kind == 4);
    snap("only-one");
    now += 5000;
    settle();
    put(2, FROST_NAM);
    check("  a second NAM too", ge_type(2) != FROST_NAM && popup_kind == 4);
    now += 5000;
    settle();
    {
        uint8_t o[9] = {0, 2, 1, 3, 4, 5, 6, 7, 8};
        put(2, FROST_TS);
        ge_web_order(o, 9);
        settle();
        check("an effect cannot go between NAM and IR",
              ge_order(0) == 0 && ge_order(1) == 1 && ge_order(2) == 2);
        {
            static const uint8_t m[9] = {1, 2, 0, 3, 4, 5, 6, 7, 8};
            ge_web_order(m, 9);
            settle();
            check("the IR block follows the NAM",
                  ge_order(0) == 2 && ge_order(1) == 0 && ge_order(2) == 1);
        }
        ge_web_order((const uint8_t[9]){0, 1, 2, 3, 4, 5, 6, 7, 8}, 9);
        settle();
        put(2, FROST_EMPTY);
    }
    {
        static const unsigned char set[] = {FROST_GATE,
                                            FROST_AUTOWAH,
                                            FROST_DYNACOMP,
                                            FROST_TS,
                                            FROST_EQ,
                                            FROST_CHORUS,
                                            FROST_DELAY,
                                            FROST_RV6,
                                            FROST_REVERB};
        unsigned i;
        for (i = 0; i < sizeof set; ++i) {
            char t[80];
            put(1, set[i]);
            {
                snprintf(t,
                         sizeof t,
                         "%s can be added next to the NAM",
                         frost_control_find(set[i])->name);
                check(t, ge_type(1) == set[i]);
                check("  and starts on", editor.desired_enabled[1] && editor.enabled[1]);
            }
        }
        (void)editor_queue_enable(&editor, 1, 0);
        settle();
        put(1, FROST_REVERB);
        check("the same effect picked again stays off",
              ge_type(1) == FROST_REVERB && !editor.enabled[1]);
    }
    {
        unsigned n = 0;
        unsigned i;
        for (i = 0; i < FROST_CATEGORIES; ++i) {
            n += picker_count(i);
        }
        sprintf((char[80]){0}, "%u", n);
        slot(1);
        ge_press();
        settle();
        ge_press();
        settle();
        view = TYPE_CATEGORY;
        pick_category = 0;
        snap("categories");
        int empty = 0;
        for (i = 0; i < 30; ++i) {
            ge_turn(i & 1 ? 1 : 3);
            if (pick_category < FROST_CATEGORIES && !picker_count(pick_category)) {
                empty = 1;
            }
            if (ge_paint()) {
                empty = 1;
            }
        }
        for (i = 0; i < 20; ++i) {
            ge_turn(-1);
            if (pick_category < FROST_CATEGORIES && !picker_count(pick_category)) {
                empty = 1;
            }
        }
        check("empty categories are skipped both ways", !empty);
    }
    put(1, FROST_GATE);
    put(2, FROST_AUTOWAH);
    put(3, FROST_DYNACOMP);
    put(4, FROST_TS);
    put(5, FROST_TIMMY);
    put(6, FROST_CHORUS);
    put(7, FROST_DELAY);
    put(8, FROST_REVERB);
    check("the heavier reverb as the ninth block is refused with a reason",
          ge_type(8) != FROST_REVERB && popup_kind == 2);
    snap("limit");
    now += 5000;
    settle();
    put(8, FROST_RV6);
    check("NAM and eight effects fit together",
          ge_type(7) == FROST_DELAY && ge_type(8) == FROST_RV6);
    /* the estimate counts the link in both blocks, so that heaviest chain is 1,800 cycles over with
     * an IR in GATE's place */
    put(1, FROST_IR);
    check("an IR in GATE's place there is refused with a reason",
          ge_type(1) != FROST_IR && popup_kind == 2);
    now += 5000;
    settle();
    put(2, FROST_GATE);
    put(1, FROST_IR);
    check("NAM, IR and seven effects fit together",
          ge_type(1) == FROST_IR && ge_type(2) == FROST_GATE && ge_type(8) == FROST_RV6);
    snap("chain-ir");
    put(1, FROST_GATE);
    put(2, FROST_AUTOWAH);
    back();
    settle();
    snap("chain");
    {
        unsigned i;
        unsigned n = 0;
        unsigned t[FROST_SLOT_COUNT];
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            n += ge_type(i) != FROST_EMPTY;
            t[i] = ge_type(i);
        }
        printf("   chain NAM GATE ENVWAH COMP DRIVE TIMMY CHORUS DELAY REVERB: %u blocks, estimate "
               "%u of 211000\n",
               n,
               frost_load_estimate(t));
    }
    {
        unsigned i;
        unsigned r = 1;
        for (i = 0; i < FROST_EFFECTS; ++i) {
            unsigned t[FROST_SLOT_COUNT];
            unsigned k;
            unsigned ok = 0;
            unsigned fits;
            for (k = 0; k < FROST_SLOT_COUNT; ++k) {
                t[k] = FROST_EMPTY;
            }
            t[0] = i;
            fits = frost_load_fits(t);
            for (k = 0; k < sizeof frost_picker_types; ++k) {
                ok |= frost_picker_types[k] == i;
            }
            if (i == FROST_BOOST || i == FROST_LOWPASS || i == FROST_CALI_EQ) {
                continue; /* old presets' types: loaded as GAIN, HLPF and EQ-5 */
            }
            if ((fits != 0) != (ok != 0)) {
                printf("   type %u fits %u, in picker %u\n", i, fits, ok);
                r = 0;
            }
        }
        check("the DSP takes exactly the effects in the picker", r);
    }
    {
        unsigned k;
        unsigned ty[FROST_SLOT_COUNT];
        unsigned o[FROST_SLOT_COUNT];
        unsigned r1;
        unsigned r2;
        static FrostChain ch;
        frost_chain_init(&ch);
        ch.started = 1;
        for (k = 0; k < FROST_SLOT_COUNT; ++k) {
            ty[k] = FROST_EMPTY;
            o[k] = k;
        }
        ty[0] = FROST_NAM;
        r1 = (unsigned)frost_chain_request_route_large(&ch, ty, o, FROST_SLOT_COUNT);
        frost_chain_init(&ch);
        ch.started = 1;
        ty[1] = FROST_NAM;
        r2 = (unsigned)frost_chain_request_route_large(&ch, ty, o, FROST_SLOT_COUNT);
        ty[2] = FROST_IR;
        ty[1] = FROST_IR;
        r2 |= (unsigned)frost_chain_request_route_large(&ch, ty, o, FROST_SLOT_COUNT);
        ty[2] = FROST_EMPTY;
        r1 &= (unsigned)frost_chain_request_route_large(&ch, ty, o, FROST_SLOT_COUNT);
        check("the DSP takes a NAM and an IR, refuses two of either", r1 && !r2);
    }
    /* every control of every offered effect, by knob, at both ends, down to the DSP */
    {
        unsigned i;
        unsigned k;
        unsigned q;
        unsigned n = 0;
        unsigned wrong = 0;
        for (k = 1; k < FROST_SLOT_COUNT; ++k) {
            if (ge_type(k) != FROST_EMPTY) {
                put(k, FROST_EMPTY);
            }
        }
        for (i = 0; i < sizeof frost_picker_types; ++i) {
            unsigned ty = frost_picker_types[i];
            unsigned s = ty == FROST_NAM ? 0u : 1u;
            const FrostControlEffect *e;
            if (ty == FROST_EMPTY) {
                continue;
            }
            now += 5000;
            settle();
            if (ty == FROST_REVERB) {
                put(0, FROST_EMPTY);
                s = 1;
            }
            put(s, ty);
            e = frost_control_find(ty);
            if (ge_type(s) != ty) {
                printf("   %s not placed\n", e->name);
                wrong = 1;
                continue;
            }
            if (ty == FROST_NAM) {
                ir_cabs[0] = 1;
                ++generation;
            } /* a full old preset's NAM: its cab's three knobs too */
            for (q = 0; q < e->count; ++q) {
                int end;
                for (end = 0; end < 2; ++end) {
                    int j;
                    float want;
                    const FrostEffect *d = frost_effect_find(ty);
                    if (ty == FROST_NAM && !q) {
                        ++n;
                        continue;
                    } /* MODEL: the list, checked above */
                    view = PARAMETERS;
                    for (j = 0; j < 30; ++j) {
                        unsigned pk = 99;
                        if (row_kind(e, (unsigned)j, &pk) == ROW_PARAM && pk == q) {
                            break;
                        }
                    }
                    parameter = (unsigned)j;
                    param_head = 0;
                    view = VALUE;
                    ++generation;
                    settle();
                    for (j = 0; j < 40; ++j) {
                        ge_turn(end ? 200 : -200);
                    }
                    settle();
                    want = end ? d->parameters[q].maximum : d->parameters[q].minimum;
                    (void)want;
                    {
                        const Parameter desc = editor_eq_parameter(e, q);
                        int v = ge_value(s, q);
                        int lim = end ? desc.maximum : desc.minimum;
                        float a = frost_chain.slots[s].target[q];
                        ++n;
                        if (v != lim || ge_type(s) != ty ||
                            !(a >= d->parameters[q].minimum - 1e-3f &&
                              a <= d->parameters[q].maximum + 1e-3f)) {
                            printf("   %s %s: %d, limit %d, DSP %.3f, popup %u, view %u row %u\n",
                                   e->name,
                                   e->p[q].name,
                                   v,
                                   lim,
                                   a,
                                   popup_kind,
                                   view,
                                   parameter);
                            wrong = 1;
                            now += 5000;
                            settle();
                        }
                        if (end && !(ty == FROST_REVERB && q == 1) &&
                            frost_chain.slots[s].target[q] == 0.0f && lim != 0 &&
                            d->parameters[q].maximum != 0.0f) {
                            printf("   %s %s stays 0\n", e->name, e->p[q].name);
                            wrong = 1;
                        }
                    }
                }
            }
            if (ty == FROST_IR) {
                put(1, FROST_EMPTY);
            }
        }
        printf("   %u control ends turned\n", n);
        check("every control reaches the DSP at both ends", !wrong && n > 40);
        back();
    }
    {
        static const unsigned types[] = {FROST_EQ, FROST_GE5, FROST_GE7, FROST_GE9, FROST_BASSEQ};
        int correct = 1;
        for (unsigned i = 0; i < 5u; ++i) {
            put(1, types[i]);
            const FrostControlEffect *e = frost_control_find(types[i]);
            const FrostGraphicView *g = eq_view_graphic(types[i]);
            const unsigned level = g->level;
            if (strcmp(e->p[level].name, "LEVEL") ||
                (g->bass && strcmp(e->p[g->instr].name, "INSTR"))) {
                correct = 0;
            }
            for (unsigned row = 0; row < e->count; ++row) {
                unsigned index = 99;
                if (row_kind(e, row, &index) != ROW_PARAM || index != row) {
                    correct = 0;
                }
            }
            const unsigned gain_rows[] = {level, g->first + g->count - 1u};
            for (unsigned j = 0; j < 2u; ++j) {
                const unsigned row = gain_rows[j];
                (void)editor_queue_parameter(&editor, 1, row, 0);
                settle();
                parameter = row;
                param_head = 0;
                view = VALUE;
                now += 100u;
                ge_turn(1);
                settle();
                check("one slow graphic EQ detent raises level or gain by 0.1 dB",
                      ge_value(1, row) == 1);
                now += 100u;
                ge_turn(-1);
                settle();
                check("one reverse detent returns level or gain to 0 dB", ge_value(1, row) == 0);
            }
        }
        check("graphic EQ row order matches parameter indices", correct);
    }
    put(1, FROST_GE9);
    ge_press();
    settle();
    {
        const FrostControlEffect *e = frost_control_find(FROST_GE9);
        for (unsigned r = 0; r < row_total(e); ++r) {
            unsigned p = 99;
            if (row_kind(e, r, &p) == ROW_PARAM && p == 9) {
                parameter = r;
                break;
            }
        }
        param_head = 0;
        view = VALUE;
        ++generation;
        snap("eq-9-logarithmic");
        /* 16 kHz is about 96% across log(50 Hz) to log(20 kHz), at x=146. */
        check("EQ-9 marks its 16 kHz shelf on the logarithmic axis", pixels[40 * 160 + 146] == INK);
        (void)editor_queue_parameter(&editor, 1, 7, 120);
        settle();
        (void)editor_queue_parameter(&editor, 1, 8, -120);
        settle();
        snap("eq-9-band-fills");
        const uint16_t boost = pixels[38 * 160 + eq_view_x(4000.0f, 50.0f, 20000.0f)];
        const uint16_t cut = pixels[42 * 160 + eq_view_x(8000.0f, 50.0f, 20000.0f)];
        check("the EQ-9 boost is pink and the cut green with preceding bands flat",
              (boost >> 11) * 2u > ((boost >> 5) & 63u) && (cut >> 11) * 2u < ((cut >> 5) & 63u));
        parameter = 7;
        ++generation;
        snap("eq-9-selected-band-fill");
        const uint16_t selected_fill = pixels[38 * 160 + eq_view_x(4000.0f, 50.0f, 20000.0f)];
        check("selecting the boosted band brightens its fill",
              (selected_fill >> 11) > (boost >> 11) + 8u);
        (void)editor_queue_parameter(&editor, 1, 0, 120);
        settle();
        check("the graphic EQ node shows the band's gain plus Level",
              pixels[26 * 160 + eq_view_x(4000.0f, 50.0f, 20000.0f)] == INK);
    }
    {
        const int low = eq_view_x(200.0f, 20.0f, 22000.0f) - eq_view_x(100.0f, 20.0f, 22000.0f);
        const int high = eq_view_x(16000.0f, 20.0f, 22000.0f) - eq_view_x(8000.0f, 20.0f, 22000.0f);
        float first;
        float last;
        eq_view_graphic_limits(eq_view_graphic(FROST_GE7), &first, &last);
        check("octaves have equal width across the EQ plot",
              low >= 14 && low <= 15 && high >= 14 && high <= 15);
        check("EQ-7 uses the web bounds in both instrument modes",
              first == 40.0f && last == 8250.0f);
    }
    {
        static const unsigned types[] = {FROST_EQ, FROST_GE5, FROST_GE7, FROST_GE9, FROST_BASSEQ};
        const uint16_t curve = COLOR(211, 235, 245);
        int fits = 1;
        for (unsigned i = 0; i < 5u; ++i) {
            put(1, types[i]);
            const FrostGraphicView *g = eq_view_graphic(types[i]);
            for (unsigned mode = 0; mode < (g->bass ? 2u : 1u); ++mode) {
                if (g->bass) {
                    (void)editor_queue_parameter(&editor, 1, g->instr, mode);
                }
                for (int gain = -150; gain <= 150; gain += 300) {
                    for (unsigned p = 0; p < g->count + (g->bass ? 2u : 1u); ++p) {
                        if (!g->bass || p != g->instr) {
                            (void)editor_queue_parameter(&editor, 1, p, gain);
                        }
                    }
                    settle();
                    parameter = g->level;
                    param_head = 0;
                    view = VALUE;
                    ++generation;
                    (void)ge_paint();
                    if (g->bass && ge_value(1, g->instr) != (int)mode) {
                        fits = 0;
                    }
                    for (unsigned p = 0; p < g->count + (g->bass ? 2u : 1u); ++p) {
                        if (!g->bass || p != g->instr) {
                            if (ge_value(1, p) != gain) {
                                fits = 0;
                            }
                        }
                    }
                    int seen = 0;
                    for (int y = EQ_VIEW_TOP; y <= EQ_VIEW_CENTRE + EQ_VIEW_HALF_HEIGHT; ++y) {
                        for (int x = EQ_VIEW_LEFT; x <= EQ_VIEW_RIGHT; ++x) {
                            if (pixels[y * 160 + x] == curve) {
                                seen = 1;
                                if (y <= EQ_VIEW_TOP + 1 ||
                                    y >= EQ_VIEW_CENTRE + EQ_VIEW_HALF_HEIGHT - 1) {
                                    fits = 0;
                                }
                            }
                        }
                    }
                    if (!seen) {
                        fits = 0;
                    }
                }
            }
        }
        check("graphic EQ plots fit all cuts and boosts with Level at the same extreme", fits);
    }
    {
        static const unsigned types[] = {FROST_PEQ2, FROST_PARAMETRIC_EQ};
        for (unsigned i = 0; i < 2u; ++i) {
            const unsigned last = 4u + 3u * i;
            put(1, types[i]);
            (void)editor_queue_parameter(&editor, 1, 0, 2);
            settle();
            check("newly activated last shelf defaults to HIGH through the DSP",
                  ge_value(1, last) == 1 && frost_chain.slots[1].target[last] == 1.0f);
            (void)editor_queue_parameter(&editor, 1, last, 0);
            settle();
            (void)editor_queue_parameter(&editor, 1, 0, 1);
            settle();
            (void)editor_queue_parameter(&editor, 1, 0, 2);
            settle();
            check("an explicitly chosen LOW shelf survives reactivation",
                  ge_value(1, last) == 0 && frost_chain.slots[1].target[last] == 0.0f);
        }
    }
    {
        static const unsigned types[] = {FROST_PEQ1, FROST_PEQ2, FROST_PARAMETRIC_EQ};
        static const unsigned ranges[] = {24, 48, 60};
        static const unsigned boosted_rows[] = {19, 19, 15};
        int matches = 1;
        for (unsigned i = 0; i < 3u; ++i) {
            put(1, types[i]);
            (void)editor_queue_parameter(&editor, 1, 0, 0);
            settle();
            for (unsigned b = 0; b <= i; ++b) {
                (void)editor_queue_parameter(&editor, 1, 3u * b + 2u, 1000);
                (void)editor_queue_parameter(&editor, 1, 3u * b + 3u, 180);
            }
            settle();
            parameter = 3;
            param_head = 0;
            view = VALUE;
            ++generation;
            snap(i == 0 ? "peq-1-boost" : i == 1 ? "peq-2-stacked-boost" : "peq-3-stacked-boost");
            /* 1 kHz lands at x=88 on a 20 Hz–22 kHz logarithmic plot. */
            const uint16_t curve = COLOR(211, 235, 245);
            if (eq_view_peq_range(i + 1u, 18u) != ranges[i] ||
                pixels[boosted_rows[i] * 160u + 88u] != (i ? curve : INK)) {
                matches = 0;
            }
            for (unsigned b = 0; b <= i; ++b) {
                (void)editor_queue_parameter(&editor, 1, 3u * b + 3u, -180);
            }
            settle();
            if (pixels[(80u - boosted_rows[i]) * 160u + 88u] != (i ? curve : INK)) {
                matches = 0;
            }
            if (i == 2u) {
                check("the PEQ node tracks one band's gain with three bands stacked",
                      pixels[48u * 160u + 88u] == INK);
            }
        }
        check("PEQ graph matches the web scale and fits stacked boosts and cuts", matches);
    }
    {
        static const unsigned types[] = {FROST_PEQ1, FROST_PEQ2, FROST_PARAMETRIC_EQ};
        static const struct {
            int detents;
            int frequency;
        } turns[] = {
            {1, 990},
            {1, 1000},
            {1, 1100},
            {-1, 1000},
            {-1, 990},
            {3, 1200},
            {-3, 990},
        };
        static const struct {
            int frequency;
            const char *label;
        } readouts[] = {
            {990, "990 Hz"},
            {1000, "1.0 kHz"},
            {1250, "1.3 kHz"},
        };
        int stepping = 1;
        int labels = 1;
        for (unsigned i = 0; i < 3u; ++i) {
            const unsigned freq = 3u * i + 2u;
            put(1, types[i]);
            (void)editor_queue_parameter(&editor, 1, freq, 980);
            settle();
            parameter = freq;
            param_head = 0;
            view = VALUE;
            for (unsigned j = 0; j < sizeof turns / sizeof turns[0]; ++j) {
                ge_turn(turns[j].detents);
                settle();
                if (ge_value(1, freq) != turns[j].frequency) {
                    stepping = 0;
                }
            }
            for (unsigned j = 0; j < sizeof readouts / sizeof readouts[0]; ++j) {
                (void)editor_queue_parameter(&editor, 1, freq, readouts[j].frequency);
                settle();
                ++generation;
                (void)ge_paint();
                rect(96, 0, 64, 10, BG);
                text(156 - (int)length(readouts[j].label) * 6, 3, readouts[j].label, INK);
                for (unsigned row = 0; row < 10u; ++row) {
                    if (memcmp(framebuffer + 160u * row + 96u,
                               pixels + 160u * row + 96u,
                               64u * sizeof(uint16_t))) {
                        labels = 0;
                    }
                }
            }
        }
        check("PEQ PARA steps 10 Hz below 1 kHz and 100 Hz above it", stepping);
        check("PEQ graph shows Hz below 1 kHz and tenths of a kHz above", labels);
    }
    {
        static const struct {
            unsigned type;
            unsigned param;
            int value;
            const char *label;
        } cases[] = {
            {FROST_EQ, 2, 120, "12.0 dB"},
            {FROST_GE5, 1, 100, "10.0 dB"},
            {FROST_GE7, 3, -120, "-12.0 dB"},
            {FROST_GE9, 9, -150, "-15.0 dB"},
            {FROST_HLPF, 0, 80, "80 Hz"},
            {FROST_HLPF, 2, 1200, "1.2 kHz"},
            {FROST_HLPF, 4, 0, "12 dB"},
            {FROST_LH_SHELF, 0, 500, "500 Hz"},
        };
        char shown[24];
        int matches = 1;
        for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
            const FrostControlEffect *e = frost_control_find(cases[i].type);
            eq_formatted(shown, &e->p[cases[i].param], cases[i].value);
            if (strcmp(shown, cases[i].label)) {
                matches = 0;
            }
        }
        globals.eq[0].hz = 1100;
        settings_value(SET_EQ_F1, shown);
        check("graphic, shelf, pass and Global EQ readouts use spaced SI units",
              matches && !strcmp(shown, "1.1 kHz"));
    }
    check("no preset is listed yet", !store_preset(0) && preset_step(255, 1) == 255);
    check("playing and editing write nothing to the flash",
          host_flash_ops == 0 && !memcmp(before, host_files, sizeof before));
    /* GLOBAL EQ takes DSP load only while it does something, and never the room of a chain that is
     * already there. */
    ge_init();
    host_load_budget = 211000u;
    settle();
    settle();
    put(1, FROST_GATE);
    put(2, FROST_AUTOWAH);
    put(3, FROST_DYNACOMP);
    put(4, FROST_TS);
    put(5, FROST_TIMMY);
    put(6, FROST_CHORUS);
    put(7, FROST_DELAY);
    put(8, FROST_RV6);
    check("the nine-block chain is there with GLOBAL EQ off", ge_type(8) == FROST_RV6);
    now += 5000;
    settle();
    globals.eq_enabled = 1;
    settle();
    settle();
    check("GLOBAL EQ on with flat bands costs nothing", globals.eq_enabled && popup_kind != 6);
    globals.eq[0].gain_ddb = 60;
    for (unsigned i = 0; i < 40u && globals.eq_enabled; ++i) {
        now += 20;
        settle();
    }
    check("without room it is switched off with a reason, its bands kept",
          !globals.eq_enabled && globals.eq[0].gain_ddb == 60 && popup_kind == 6 && !ge_dsp_eq(0));
    snap("global-eq-limit");
    check("  the chain stays", ge_type(8) == FROST_RV6 && ge_type(7) == FROST_DELAY);
    now += 5000;
    settle();
    put(8, FROST_EMPTY);
    globals.eq_enabled = 1;
    now += 5000;
    settle();
    settle();
    check("with room it plays", globals.eq_enabled && ge_dsp_eq(0) == 6);
    ge_audio(100);
    check("EQ is charged after it settles", ge_eq_active() == 1u && ge_eq_reserve() != 0u);
    put(8, FROST_RV6);
    check("  and then counts against a new block", ge_type(8) != FROST_RV6 && popup_kind == 2);
    now += 5000;
    settle();
    globals.eq_enabled = 0;
    now += 5000;
    settle();
    settle();
    /* The controller's UI can take long enough to finish the glide while
     * navigating to another block. Exercise the DSP's in-flight admission
     * directly in test_global_eq.py; here wait for actual processing to stop. */
    ge_audio(100);
    now += 5000;
    settle();
    put(8, FROST_RV6);
    check("the chain fits once the EQ processing stops",
          ge_type(8) == FROST_RV6 && ge_eq_active() == 0u && !ge_eq_reserve());
    printf("%s\n", bad ? "FAILED" : "PASSED");
    return bad;
}
