/* Generic six-slot editor implementation, selected by FROST_SLOT_EDITOR.
 * No DSP kernels, allocation, asset loading, storage writes or audio enable. */
#include <stdint.h>
#include "gp5_firmware.h"
#include "hal/tick.h"
#include "font5x7.h"
#include "display_color.h"
#include "editor_client.h"
#include "preset_client.h"
#include "capture_client.h"
#include "bank_read.h"
#include "editor_client.h"
#include "preset_store.h"
#include "global_settings.h"
#include "engine/peq_controls.h"
#include "ir_file_client.h"
#include "firmware/protocol/expression_wire.h"
#ifdef FROST_FACTORY_PRESETS
#include "factory_store.h"
#endif
#include "setlist.h"
#include "tuner_client.h"
#ifdef FROST_IR_LINK
#include "ir_link.h"
#endif
#ifdef FROST_DSP_USAGE
#include "dsp_usage.h"
static FrostDSPUsage dsp_usage;
static unsigned dsp_usage_dirty;
static unsigned dsp_usage_band;
void fw_dsp_report(const uint8_t *p, unsigned n)
{
    frost_dsp_usage_report(&dsp_usage, p, n, gp5_ms());
}
#endif
#ifdef FROST_LINE_TEST
#include "line_control.h"
static FrostLineControl line_control;
#endif
#define BG COLOR(6, 12, 24)
/* Text contrast: INK is full white and MUTED / WIRE are lighter than before, so the 1-pixel font
 * stays readable on the real panel (it shows dark colours darker than a PC screen). */
#define INK COLOR(255, 255, 255)
#define FOCUS COLOR(40, 156, 255)
#define SELECTION COLOR(12, 36, 76)
#define WIRE COLOR(98, 136, 186)
#define MUTED COLOR(178, 194, 214)
/* The blocks' colours on the screen: the website's "Color Dark" hues per category (web/color.js
 * PAINT_DARK: amber, burnt orange, seafoam, violet, orchid, cobalt, slate, oxblood, olive), pushed
 * brighter and more saturated so they read on the small panel and keep the dark block text legible.
 * The footswitch LED (LED ON: EFFECT) uses them too, so the light matches the selected block.
 * (frost_category_rgb in control_catalog.h holds the same colours for the website.) */
static const unsigned long frost_screen_rgb[FROST_CATEGORIES] = {
    0xFFAE1F,  /* OVERDRIVE  amber */
    0xFF6A2B,  /* DISTORTION burnt orange */
    0x1FD6C2,  /* DELAY      seafoam */
    0x9C7BFF,  /* REVERB     violet */
    0xF25CCB,  /* MODULATION orchid */
    0x3D8EFF,  /* DYNAMICS   cobalt */
    0xA9B6CC,  /* UTILITY    slate */
    0xFF4545,  /* AMP        oxblood, lit */
    0xB8DC2E,  /* PITCH      olive, lit */
    0x52A9EC}; /* EQ         blue */
static uint16_t category_color(unsigned c)
{
    unsigned shown = c < FROST_CATEGORIES ? c : 0u;
    unsigned long rgb = frost_screen_rgb[shown];
    return COLOR((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}
static uint16_t effect_color(unsigned type)
{
    return category_color(frost_type_category(type));
}
/* The letters on a lit block: white on the deep cobalt (DYNAMICS) and red (AMP), dark on the light
 * colours. */
static uint16_t category_ink(unsigned c)
{
    return c == 5u || c == 7u ? INK : BG;
}
static uint16_t effect_ink(unsigned type)
{
    return category_ink(frost_type_category(type));
}
/* The selection ring: FOCUS blue, but white around the cobalt DYNAMICS/EQ blocks, where the blue
 * ring vanished (2026-12-10, a tester's photo of the EQ picker). */
static uint16_t category_focus(unsigned c)
{
    return c == 5u ? INK : FOCUS;
}
static uint16_t effect_focus(unsigned type)
{
    return type == FROST_EMPTY ? FOCUS : category_focus(frost_type_category(type));
}
typedef FrostControlParameter Parameter;
enum {
    CHAIN,
    PARAMETERS,
    VALUE,
    PRESETS,
    PRESET_CONFIRM,
    VIEW_RETIRED_5,
    VIEW_RETIRED_6 /* IR SOURCE picker, removed; numbers kept */,
    TYPE_CATEGORY,
    TYPE_MODEL,
    SETTINGS,
    SETTINGS_VALUE,
    SETTINGS_CONFIRM,
    PRESET_HOME,
    STOMP,
    TUNER,
    SETLIST_HOME,
    NAM_LIST,
    IR_LIST /* the NAM model and CAB IR pickers, lists like PRESETS */,
    PRESET_NAME /* PRESETS -> NAME: the name editor */,
    FROST_PEDALBOARD,
    FROST_BOARD_CTL_LIST,
    FROST_PRESET_COLOR
};
static FrostEditor editor;
static FrostPresetClient preset_client;
static FrostCaptureClient capture_client;
/* The first NAM block's MODEL: the capture the controller plays (ir_file_client.h). */
static void nam_model_select(const FrostEditor *e)
{
    unsigned i;
    int v;
    if (!editor_editable(e)) {
        return;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (e->types[e->order[i]] == FROST_NAM) {
            v = editor_integer(e, e->order[i], 0);
            nam_model_wanted = v > 0 && v <= FROST_CAPTURE_SLOTS ? (unsigned)v : 0u;
            return;
        }
    }
}
static FrostGlobalClient global_client;
static FrostTunerClient tuner_client;
/* Stage 2c: footswitch hold on a home screen opens the tuner, or steps back with FOOTSWITCH -> HOLD
 * = BACK (docs/User%20Guide.md). */
static unsigned foot_down;
static unsigned foot_long;
static unsigned foot_pending;
static unsigned tuner_ref_dirty;
static unsigned tuner_ref_unlocked;
static uint32_t foot_down_ms;
static unsigned tuner_home; /* the home view to return to */
/* Stage 2b: global settings menu, home screens, long press (docs/User%20Guide.md). */
enum {
    SET_IN_GAIN,
    SET_OUT_LEVEL,
    SET_OUT_MODE,
    SET_CAB,
    SET_BRIGHT,
    SET_HOME,
    SET_HOLD,
    SET_VERSION,
    SET_RESET,
    SET_FACTORY,
    SET_EQ_BASS,
    SET_EQ_MIDDLE,
    SET_EQ_TREBLE,
    SET_TAP_NOTE,
    SET_TEMPO_LIGHT,
    SET_TAP_TEMPO,
    SET_TAP_TARGET,
    SET_BACK,
    SET_FOOTSWITCH,
    SET_FIRMWARE,
    SET_DIRECT_MONITOR,
    SET_BLUETOOTH,
    SET_LED_ON,
    SET_LED_OFF,
    SET_CHAIN,
    SET_LIST,
    SET_USB_REC,
    SET_INSTRUMENT,
    SET_LOOP,
    SET_EQ_F1,
    SET_EQ_F2,
    SET_EQ_F3,
    SET_EQ_Q1,
    SET_EQ_Q2,
    SET_EQ_Q3,
    SET_EQ_POWER,
    SET_EQ_SHELVES,
    FROST_SET_BYPASS_TYPE,
    FROST_SET_ARTWORK,
    SET_ROWS
};
#define FROST_LONG_PRESS_MS 700u
#define FROST_HOME_RETURN_MS 15000u
/* FOOTSWITCH -> LED ON / LED OFF (global_settings.h FROST_LED_*): names on screen and colours
 * (0..32 per channel). MINT and DIM RED are the platform's own on/bypass light; EFFECT uses the
 * category colour of the selected effect. */
static const char *const led_on_names[FROST_LED_ON_CHOICES] = {
    "MINT", "GREEN", "BLUE", "ICE", "PURPLE", "PINK", "RED", "ORANGE", "YELLOW", "WHITE", "EFFECT"};
static const uint32_t led_on_rgb[FROST_LED_ON_CHOICES] = {1u,
                                                          GP5_LED(0, 32, 0),
                                                          GP5_LED(0, 6, 32),
                                                          GP5_LED(6, 22, 32),
                                                          GP5_LED(18, 0, 32),
                                                          GP5_LED(32, 3, 16),
                                                          GP5_LED(32, 0, 0),
                                                          GP5_LED(32, 9, 0),
                                                          GP5_LED(32, 26, 0),
                                                          GP5_LED(28, 32, 32),
                                                          0u};
static const char *const led_off_names[FROST_LED_OFF_CHOICES] = {
    "DIM RED", "DARK", "DIM BLUE", "DIM WHITE", "DIM EFFECT"};
static const uint32_t led_off_rgb[FROST_LED_OFF_CHOICES] = {
    0u, GP5_LED(0, 0, 0), GP5_LED(0, 1, 5), GP5_LED(2, 2, 2), 0u};
/* 32k: Global settings is a menu tree. Entries are SET_* rows (leaves),
 * SET_BACK (one level up; saves and leaves at the top) or a submenu. The
 * highlighted leaf stays in settings_row, so editing is unchanged. */
/* 2026-12-19: the footswitch settings (what a tap does, HOLD, LED ON, LED OFF) have their own
 * FOOTSWITCH menu, out of DISPLAY. Only the menus moved: the settings and their storage are
 * unchanged. */
enum { SM_TOP, SM_AUDIO, SM_DISPLAY, SM_SYSTEM, SM_EQ, SM_TAP, SM_FOOT, SM_MENUS };
enum { SE_AUDIO = 64, SE_DISPLAY, SE_SYSTEM, SE_EQ, SE_TAP, SE_FOOT };
static const uint8_t settings_menus[SM_MENUS][13] = {
    {SE_AUDIO, SE_DISPLAY, SE_FOOT, SE_TAP, SE_SYSTEM, SET_BACK, 255, 255, 255},
#ifdef FROST_USB_AUDIO
    {SET_IN_GAIN,
     SET_OUT_LEVEL,
     SET_OUT_MODE,
     FROST_SET_BYPASS_TYPE,
     SET_CAB,
     SE_EQ,
     SET_DIRECT_MONITOR,
     SET_INSTRUMENT,
     SET_BACK,
     255},
#else
    {SET_IN_GAIN,
     SET_OUT_LEVEL,
     SET_OUT_MODE,
     FROST_SET_BYPASS_TYPE,
     SET_CAB,
     SE_EQ,
     SET_INSTRUMENT,
     SET_BACK,
     255},
#endif
    {SET_HOME, SET_CHAIN, SET_LIST, SET_LOOP, SET_BRIGHT, FROST_SET_ARTWORK, SET_BACK, 255, 255},
#ifdef FROST_USB_AUDIO
    {SET_FIRMWARE, SET_VERSION, SET_BLUETOOTH, SET_RESET, SET_FACTORY, SET_BACK, 255, 255, 255},
#else
    {SET_FIRMWARE, SET_VERSION, SET_RESET, SET_FACTORY, SET_BACK, 255, 255, 255, 255},
#endif
    {SET_EQ_POWER,
     SET_EQ_SHELVES,
     SET_EQ_Q1,
     SET_EQ_F1,
     SET_EQ_BASS,
     SET_EQ_Q2,
     SET_EQ_F2,
     SET_EQ_MIDDLE,
     SET_EQ_Q3,
     SET_EQ_F3,
     SET_EQ_TREBLE,
     SET_BACK,
     255},
    {SET_TAP_TEMPO, SET_TAP_NOTE, SET_TAP_TARGET, SET_TEMPO_LIGHT, SET_BACK, 255, 255, 255, 255},
    {SET_FOOTSWITCH, SET_HOLD, SET_LED_ON, SET_LED_OFF, SET_BACK, 255, 255, 255, 255}};
/* Submenu entry SE_* <-> menu SM_*: SE_AUDIO..SE_SYSTEM map in order. */
static unsigned settings_submenu(unsigned entry)
{
    if (entry == SE_EQ) {
        return SM_EQ;
    }
    if (entry == SE_TAP) {
        return SM_TAP;
    }
    if (entry == SE_FOOT) {
        return SM_FOOT;
    }
    return SM_AUDIO + entry - SE_AUDIO;
}
static unsigned settings_menu_entry(unsigned menu)
{
    return menu == SM_EQ     ? SE_EQ
           : menu == SM_TAP  ? SE_TAP
           : menu == SM_FOOT ? SE_FOOT
                             : SE_AUDIO + menu - SM_AUDIO;
}
static unsigned settings_menu;
static unsigned settings_pos;
static unsigned boot_nam_on;
static unsigned factory_stage;
static unsigned settings_row;
static unsigned settings_dirty;
static unsigned settings_confirm;
static unsigned para_down;
static unsigned para_long;
static unsigned current_preset;
static unsigned last_preset_dirty;
static unsigned boot_load_done;
/* The website's looper (CC 42 on channel 16, midi_control.h): while the page keeps sending it, the
 * footswitch light shows the looper instead of the effect. 0 off, 1 loop mode (nothing recording),
 * 2 recording, 3 overdubbing, 4 playing, 5 waiting for the bar (flashes), 6 drum mode. CC 43 = loop
 * position (0..127), CC 44 = track + 4 * section; while the state is on, the screen shows the
 * looper over the usual view (render_loop). */
static unsigned loop_state;
static unsigned loop_pos;
static unsigned loop_info;
static uint32_t loop_state_ms;
/* the page repeats the state every second; silence = looper gone */
#define FROST_LOOP_KEEP_MS 2500u
static uint32_t para_down_ms;
static uint32_t last_input_ms;
static uint16_t recall_old_cabs[FROST_SLOT_COUNT];
static unsigned recall_pending;
static unsigned recall_previous;
static unsigned ctl_mask;
static unsigned recall_ctl_mask;
/* ctl_pending: FOOT_CTL or FOOT_AB, a tap waiting for its release */
static unsigned ctl_pending;
static unsigned ab_preset = 255u; /* FOOT_AB: the preset before the current one, 255 none yet */
static uint8_t ctl_types[FROST_SLOT_COUNT];
/* Assignments follow stable slot IDs through reordering, but replacements default off. */
static void ctl_sync(void)
{
    unsigned i;
    if (!editor.ready || preset_client.state || recall_pending) {
        return;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (ctl_types[i] != editor.types[i] || editor.types[i] == FROST_EMPTY) {
            ctl_mask &= ~(1u << i);
        }
        ctl_types[i] = editor.types[i];
    }
}
static unsigned editor_transport_status;
static unsigned midi_volume = 127;
static void midi_init(void);
static void midi_boot(void);
/* HOME is the single source of truth, including returns through the MIDI tuner. */
static int board_mode(void)
{
    return globals.home == FROST_HOME_PEDALBOARD;
}
static unsigned board_tuner_inhibit;
static unsigned board_group;
static unsigned board_ctl_pos;
enum { FROST_FOOT_BOARD_PENDING = FROST_FOOT_MODES, FROST_FOOT_BOARD_GROUP_PENDING };
static unsigned home_view(void)
{
    return globals.home == FROST_HOME_PEDALBOARD ? FROST_PEDALBOARD
           : globals.home == HOME_STOMP          ? STOMP
                                                 : CHAIN;
}
/* The LIST screen (DISPLAY -> LIST), a stop before block 1 in CHAIN and STOMP: the preset or the
 * setlist, full screen; list_base is the home it was reached from (PARA goes back to its blocks).
 */
static unsigned list_view(void)
{
    return globals.home != FROST_HOME_PEDALBOARD && globals.list_mode == LIST_SETLIST ? SETLIST_HOME
                                                                                      : PRESET_HOME;
}
static unsigned list_base;
/* The screen at start: the home, or the setlist card when LIST is SETLIST (so its first song
 * loads). */
static unsigned start_view(void)
{
    list_base = home_view();
    return globals.home != FROST_HOME_PEDALBOARD && globals.list_mode == LIST_SETLIST ? SETLIST_HOME
                                                                                      : list_base;
}
static int is_home_view(unsigned v)
{
    return v == CHAIN || v == PRESET_HOME || v == STOMP || v == SETLIST_HOME ||
           v == FROST_PEDALBOARD;
}
static unsigned preset_choice;
static unsigned preset_action;
static unsigned preset_color_pick;
static uint32_t preset_color_crc;
static const char *preset_color_notice;
/* PRESETS -> NAME (2026-12-20): the name so far on top, the characters on a wheel below. PARA turns
 * the wheel, a press adds the character under the ring. After the characters: AUTO (the automatic
 * name, "PRESET NN"), OK (save the name) and DEL (remove the last character); the wheel opens on A,
 * so DEL is one turn back. The footswitch leaves unchanged. Only what the list shows: A-Z, space,
 * 0-9 and - . / : + (preset_label). */
static const char name_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789-./:+";
#define NAME_CHARS (sizeof name_chars - 1u)
#define NAME_AUTO NAME_CHARS
#define NAME_OK (NAME_CHARS + 1u)
#define NAME_DEL (NAME_CHARS + 2u)
#define NAME_ITEMS (NAME_CHARS + 3u)
static char name_text[17];
static unsigned name_len;
static unsigned name_pick;
static const char *name_notice;
/* Home chain: PARA also stops on the title bar (the preset); a press there opens PRESETS, whose
 * BACK returns home. */
static unsigned chain_head;
static unsigned presets_from_home;
/* Block settings: PARA also stops on the title bar (the effect's name); a press there opens the
 * effect picker. */
static unsigned param_head;
static void preset_label(unsigned i, char out[24]);
static unsigned selected;
static unsigned view;
static unsigned parameter;
static unsigned choice;
static unsigned changed;
static unsigned generation;
static unsigned draw_generation;
static unsigned band;
static unsigned pick_category;
static unsigned pick_model;
static unsigned foot_held;
static uint32_t last_para;
static uint32_t foot_edge_ms;
static uint32_t foot_raw_ms;
static unsigned foot_raw; /* footswitch debounce (foot_debounce) */
static unsigned foot_state;
static uint16_t framebuffer[160 * 80];
/* 2026-12-24 (round 4, partial redraw): a hash of each 8-row band as last sent to the screen. After
 * a render only the bands whose hash changed go out (a knob edit changes two or three of the ten),
 * so a page with one moving value sends a fraction of the 25.6 KB over SPI; a new view or a forced
 * draw sends all ten. The hash multiplies at every pixel: with a plain rotate-xor the same colour
 * change on two rows cancelled out (160 is a multiple of 32), and a block that was switched on or
 * off stayed half drawn. 40 bytes of RAM. */
static uint32_t band_sent[10];
static unsigned band_view = 0xFFu;
static unsigned band_full = 1u;
static uint32_t band_hash(const uint16_t *p)
{
    uint32_t h = 2166136261u;
    unsigned i;
    for (i = 0; i < 160u * 8u; ++i) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}
#include "draw.h"
/* the home title bar shows a message too long to share it with the DSP meter */
static unsigned title_wide;
#ifdef FROST_DSP_USAGE
void frost_render_dsp_usage(void)
{
    char value[12];
    if (view == CHAIN && title_wide) {
        return;
    }
    frost_dsp_usage_text(&dsp_usage, value);
    /* inside the title bar's outline, on its fill when PARA has selected it */
    rect(108, 1, 47, 11, view == CHAIN && chain_head ? SELECTION : BG);
    text(154 - (int)(length(value) * 6u - 1u), 3, value, INK);
}
#endif
#ifdef FROST_BOOT_SPLASH
#include "boot_logo.h"
static unsigned boot_band;
static unsigned boot_complete;
static unsigned boot_waiting;
static uint32_t boot_mark;
#endif
static unsigned picker_count(unsigned category)
{
    return (unsigned)(frost_picker_start[category + 1] - frost_picker_start[category]);
}
static unsigned picker_near(unsigned category, int by)
{
    unsigned n = FROST_CATEGORIES + 1u;
    do {
        category = (unsigned)((int)category + by + (int)n) % n;
    } while (category < FROST_CATEGORIES && !picker_count(category));
    return category;
}
static unsigned picker_type(unsigned category, unsigned index)
{
    return frost_picker_types[frost_picker_start[category] + index];
}
/* Model-specific footswitch modes are explicit parameters of the selected
 * block: DD-3 FOOT=HOLD (momentary HOLD) and VB-2 MODE=UNLATCH (enabled only
 * while held). FREEZE FOOT=LATCH (3): a press of any length toggles its HOLD (no
 * tuner from the footswitch, 2026-12-16); FOOT=MOMENT (4): HOLD is on while the footswitch is down.
 * The momentary effects (STUTTER .. HAVOC, and FORMANT) take the same FOOT (sixth) as FREEZE and
 * work the same way; their HOLD is the first parameter (STUTTER, TAPESTOP, GLITCH) or the fifth
 * (RICOCHET, FILTRAMP, HAVOC, FORMANT). Every other block keeps the selected-only bypass toggle. */
static int foot_parameter(unsigned slot, unsigned type, unsigned p)
{
    return frost_control_from_dsp(type, p, editor_float(editor.desired[slot][p]));
}
static int hold_foot(unsigned type)
{
    return type == FROST_FREEZE || type == FROST_PAD ||
           (type >= FROST_STUTTER && type <= FROST_HAVOC) || type == FROST_FORMANT;
}
static unsigned hold_index(unsigned type)
{
    return (type >= FROST_RICOCHET && type <= FROST_HAVOC) || type == FROST_FORMANT ? 4u : 0u;
}
static int foot_latch(unsigned slot)
{
    return hold_foot(editor.types[slot]) && foot_parameter(slot, editor.types[slot], 5) == 1;
}
static unsigned foot_mode(void)
{
    unsigned type = editor.types[selected];
    if (type == FROST_DD3 && foot_parameter(selected, type, 4) == 1) {
        return 1;
    }
    if (type == FROST_VB2 && foot_parameter(selected, type, 3) == 1) {
        return 2;
    }
    if (hold_foot(type)) {
        int f = foot_parameter(selected, type, 5);
        if (f == 1) {
            return 3;
        }
        if (f == 2) {
            return 4;
        }
    }
    return 0;
}
/* HOLD from the footswitch (FREEZE and the momentary effects). HOLD on a bypassed block switches it
 * on too, so it is heard. */
static int freeze_hold(unsigned slot, int on)
{
    int ok = editor_queue_parameter(&editor, slot, hold_index(editor.types[slot]), on);
    if (ok && on && !editor.desired_enabled[slot]) {
        (void)editor_queue_enable(&editor, slot, 1);
    }
    return ok;
}
static unsigned editor_position(unsigned slot)
{
    unsigned i;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (editor.order[i] == slot) {
            return i;
        }
    }
    return 0;
}
/* PARA menu rows of the selected block, top to bottom: CAB (IR only), its
 * parameters, TYPE, POSITION, REMOVE EFFECT, CTL, ACTIVE (non-empty blocks), BACK, PRESETS.
 * PRESETS stays last (one turn back from the first row). */
enum {
    ROW_PARAM,
    ROW_CAB,
    ROW_TYPE,
    ROW_POSITION,
    ROW_REMOVE,
    ROW_BACK,
    ROW_PRESETS,
    ROW_CTL,
    ROW_ACTIVE
};
/* beta.12 PRESETS list, top to bottom: SAVE CURRENT PRESET, presets 01..60, BACK.
 * preset_choice keeps the preset index (FROST_PRESETS = BACK, PRESET_ROW_SAVE =
 * the save row); the list opens on the current preset. */
#define PRESET_ROW_SAVE (FROST_PRESETS + 1u)
#define PRESET_ROWS (FROST_PRESETS + 2u)
static unsigned preset_row_pos(unsigned c)
{
    if (c == PRESET_ROW_SAVE) {
        return 0u;
    }
    if (c >= FROST_PRESETS) {
        return FROST_PRESETS + 1u;
    }
    return c + 1u;
}
static unsigned preset_row_at(unsigned pos)
{
    if (pos == 0u) {
        return PRESET_ROW_SAVE;
    }
    if (pos > FROST_PRESETS) {
        return FROST_PRESETS;
    }
    return pos - 1u;
}
/* A NAM has a CAB row only while it keeps a cab of its own (preset_store.h); the cabinet is the IR
 * block. */
static unsigned row_has_cab(void)
{
    return editor.types[selected] == FROST_IR ||
           (editor.types[selected] == FROST_NAM && ir_cabs[selected]);
}
static unsigned row_has_remove(void)
{
    return editor.types[selected] != FROST_EMPTY;
}
/* The knobs shown: a NAM without a cab leaves out the cab's three (CAB VOL, LOW CUT, HIGH CUT;
 * effects/nam). */
static unsigned row_knobs(const FrostControlEffect *e)
{
    return editor.types[selected] == FROST_NAM && !ir_cabs[selected] && e->count == 9u ? 6u
                                                                                       : e->count;
}
/* POSITION, BACK (+ CAB, + REMOVE, CTL and ON/OFF) */
static unsigned row_total(const FrostControlEffect *e)
{
    return row_knobs(e) + 2u + row_has_cab() + 3u * row_has_remove();
}
static unsigned row_kind(const FrostControlEffect *e, unsigned row, unsigned *p)
{
    if (editor.types[selected] == FROST_NAM && row_has_cab()) {
        /* NAM: MODEL, CAB, GAIN, LEVEL, tone, then the cab's knobs */
        if (row == 1u) {
            return ROW_CAB;
        }
        if (row) {
            --row;
        }
    } else if (row_has_cab()) {
        /* the cabinet: its IR selector first, then its knobs */
        if (!row) {
            return ROW_CAB;
        }
        --row;
    }
    /* the knobs, then POSITION, REMOVE, CTL, ON/OFF, BACK */
    if (row < row_knobs(e)) {
        if (p) {
            *p = row;
        }
        return ROW_PARAM;
    }
    row -= row_knobs(e);
    /* no TYPE row (the effect's block before the rows picks it), no PRESETS row */
    if (row == 0) {
        return ROW_POSITION;
    }
    --row;
    if (row_has_remove()) {
        if (!row) {
            return ROW_REMOVE;
        }
        --row;
        if (!row) {
            return ROW_CTL;
        }
        --row;
        if (!row) {
            return ROW_ACTIVE;
        }
    }
    return ROW_BACK;
}
/* A save: read back from the DSP into capture_client.words, held there until the writer is free,
 * then written. */
static unsigned save_held = 255;
static unsigned save_writing = 255;
static int save_running(void)
{
    return save_held != 255u || save_writing != 255u;
}
/* Edited since loaded. A load touches the revision before it is through: not an edit. */
static int sound_edited(void)
{
    return changed && !recall_pending;
}
/* The preset on the cards: its name; EMPTY at an empty place as loaded, UNSAVED once there is a
 * sound to save. */
static void current_name(char name[17])
{
    unsigned n;
    const char *u = "UNSAVED";
    if (current_preset < FROST_PRESETS && !sound_edited() && !save_running()) {
        u = "EMPTY";
    }
    if (current_preset < FROST_PRESETS && store_preset(current_preset)) {
        store_preset_name(current_preset, name);
        return;
    }
    for (n = 0; u[n]; ++n) {
        name[n] = u[n];
    }
    name[n] = 0;
}
static const char *editor_message(void)
{
#ifdef FROST_FACTORY_PRESETS
    if (factory_error) {
        return "FACTORY SETUP FAILED";
    }
#endif
    if (capture_client.state) {
        return "SAVING / WAIT";
    }
    if (save_running()) {
        return "SAVING / WAIT";
    }
    if (capture_client.error) {
        return "SAVE FAILED";
    }
    if (preset_client.state) {
        return "LOADING / WAIT";
    }
    if (preset_client.error == 2) {
        return "CHAIN TOO BIG";
    }
    if (preset_client.error == 3) {
        return "DSP LIMIT";
    }
    if (preset_client.error) {
        return "LOAD FAILED";
    }
    if (editor.error == 1) {
        return "DSP ERROR";
    }
    if (editor.busy) {
        return "SYNC BUSY";
    }
    if (editor.route_state) {
        return "SYNC ROUTE";
    }
    if (!editor.ready) {
        return "SYNC WAIT";
    }
    if (editor.error == 2) {
        return "ROUTE CHANGED";
    }
    if (editor.error == 3) {
        return "EDIT REJECTED";
    }
    if (editor.error == 4) {
        return "CHAIN TOO BIG";
    }
    if (editor.error == 5) {
        return "DSP LIMIT";
    }
    if (editor.error == 6) {
        return "MEMORY IN USE";
    }
    if (editor.revision == UINT32_MAX) {
        return "DSP READ ONLY";
    }
    return 0;
}
/* 32i: a refused chain (effect memory or DSP load) also shows a popup over
 * the screen for FROST_POPUP_MS. 1 = CHAIN TOO BIG, 2 = DSP LIMIT, 3 = MEMORY IN USE (2026-12-20:
 * the new block needs a memory another block holds, e.g. a delay beside SHIMMER; the popup names
 * that block), 6 = no room for GLOBAL EQ. The website reads refusal_code (live_host.h), which keeps
 * 1 and 2 only. */
#ifndef FROST_POPUP_MS
#define FROST_POPUP_MS 2500u
#endif
static unsigned popup_kind;
static unsigned popup_seen; /* popup_seen: editor.refusals already shown */
/* popup 5: what a preset of regular Frost lost here */
static unsigned old_left_out;
static unsigned old_was_fcm;
static uint32_t popup_until;
static unsigned refusal_code(void)
{
    if (editor.error == 4 || preset_client.error == 2) {
        return 1u;
    }
    if (editor.error == 5 || preset_client.error == 3) {
        return 2u;
    }
    return 0u;
}
/* Whole-pedal bypass status, shared by screen and LED.  Do not label a
 * requested or stale analog route as TRUE.  The DSP reply reports its applied
 * GPIO state, not independent electrical feedback.  Until the request is
 * acknowledged use a neutral checking state instead of an incorrect colour. */
enum {
    FROST_BYPASS_NONE,
    FROST_BYPASS_CHECKING,
    FROST_BYPASS_DIGITAL,
    FROST_BYPASS_TRUE,
    FROST_BYPASS_UNKNOWN
};
/* Presentation-only settling window: an eligible TRUE request reaches the
 * DSP's digital bypass flag before the independently acknowledged analog
 * switch. Never flash green for this normal intermediate state. A confirmed
 * digital fallback may still be displayed if analog does not settle. */
#define FROST_BYPASS_UI_SETTLE_MS 750u
#define FROST_BYPASS_UI_UNKNOWN_MS 2000u
static unsigned bypass_ui_key;
static uint32_t bypass_ui_since;
static unsigned bypass_ui_intent(uint32_t now)
{
    unsigned key = 0u;
    if (bypass_requested() && view != TUNER) {
        key = globals.analog_bypass && !globals.out_mode && !globals.usb_rec ? 2u : 1u;
    }
    if (key != bypass_ui_key) {
        bypass_ui_key = key;
        bypass_ui_since = now;
        global_ana_invalidate_route(&global_client, now);
    }
    return key;
}
static unsigned bypass_status(uint32_t now)
{
    unsigned intent = bypass_ui_intent(now);
    if (!intent) {
        return FROST_BYPASS_NONE;
    }
    if (global_ana_led(&global_client, now)) {
        bypass_ui_since = now;
        return FROST_BYPASS_TRUE;
    }
    unsigned unconfirmed = (uint32_t)(now - bypass_ui_since) >= FROST_BYPASS_UI_UNKNOWN_MS
                               ? FROST_BYPASS_UNKNOWN
                               : FROST_BYPASS_CHECKING;
    if (!global_client.known || global_client.dsp_mode != global_output_flags()) {
        return unconfirmed;
    }
    /* Only a legacy status ACK establishes that this DSP lacks the extension.
     * A timeout cannot establish the physical route. Stop displaying a progress
     * message after a bounded interval; retry without claiming true bypass. */
    if (global_client.ana_unsupported) {
        return FROST_BYPASS_DIGITAL;
    }
    if (global_client.ana_route_valid && global_client.ana_known &&
        global_client.ana_pref == globals.analog_bypass && !global_client.ana_applied &&
        (!globals.analog_bypass ||
         (uint32_t)(now - global_client.ana_time) < FROST_ANALOG_STALE_MS)) {
        if (intent == 2u && (uint32_t)(now - bypass_ui_since) < FROST_BYPASS_UI_SETTLE_MS) {
            return FROST_BYPASS_CHECKING;
        }
        return FROST_BYPASS_DIGITAL;
    }
    return unconfirmed;
}
static void popup_tick(uint32_t now)
{
    unsigned code = refusal_code();
    {
        static unsigned bypass_drawn;
        unsigned shown = bypass_status(now);
        if (shown != bypass_drawn) {
            bypass_drawn = shown;
            ++generation;
        }
    }
    if (!code && editor.error == 6) {
        code = 3u;
    }
    if (editor.refusals != popup_seen && code) {
        popup_kind = code;
        popup_until = now + FROST_POPUP_MS;
        ++generation;
    }
    popup_seen = editor.refusals;
    if (popup_kind && (int32_t)(now - popup_until) >= 0) {
        popup_kind = 0;
        ++generation;
    }
    /* The website's looper went quiet (its tab closed): when its FROST_LOOP_KEEP_MS run
     * out, redraw so the screen leaves the looper with the light (render_popup). */
    {
        static unsigned loop_drawn;
        unsigned shown = loop_state && (uint32_t)(now - loop_state_ms) < FROST_LOOP_KEEP_MS;
        if (shown != loop_drawn) {
            loop_drawn = shown;
            ++generation;
        }
    }
}
/* Footswitch tap tempo, only with GLOBAL SETTINGS -> TAP TEMPO -> TAP TEMPO ON
 * (OFF by default: the footswitch then behaves exactly as before). On a "tempo
 * block" (a delay with a TIME/RATE in ms, or a modulation effect with a rate in
 * Hz; not the ring modulator; REVERSE's TIME, kept on the beat by halving or
 * doubling into its 100..700 ms) on the Chain/Stomp screen (32v):
 *   a short press is a TAP (counted on release, timed at the press);
 *   a press-and-hold (FROST_TAP_HOLD_MS) switches the block on/off.
 * Each tap shows the TAP TEMPO overlay (BPM and ms) for 2.5 s; the tempo is the
 * average of the last taps (30..300 BPM); TAP NOTE turns it into the delay time
 * or modulation period. TAP TARGET SELECTED sets only the selected block;
 * GLOBAL sets every tempo block in the chain (as MIDI tap and clock always do).
 * The footswitch LED flashes yellow on the beat (TEMPO LIGHT), on blue while
 * the overlay is up. Controller only. */
#define FROST_TAP_TIMEOUT_MS 2500u
#define FROST_TAP_FLASH_MS 70u
#define FROST_TAP_HOLD_MS 500u
static unsigned tap_mode; /* tap_mode: overlay shown */
static unsigned tap_slot;
static unsigned tap_count;
static unsigned tap_beat_now;
static unsigned tap_pending;
static uint32_t tap_until;
static uint32_t tap_mark;
static uint32_t tap_press_ms;
static unsigned tap_beat[FROST_SLOT_COUNT];
static int tap_value[FROST_SLOT_COUNT];
static uint32_t tap_phase[FROST_SLOT_COUNT];
/* The parameter a tap sets for `type`, or -1 (no tempo control). */
static int tap_param(unsigned type)
{
    const FrostControlEffect *e = frost_control_find(type);
    unsigned j;
    unsigned cat;
    if (!e || type == FROST_EMPTY || type == FROST_RINGMOD) {
        return -1;
    }
    if (type == FROST_REVERSE) {
        return 0; /* TIME: each note comes back reversed on the beat */
    }
    cat = frost_type_category(type);
    for (j = 0; j < e->count; ++j) {
        const char *u = e->p[j].unit;
        if (cat == FROST_CATEGORY_DELAY && u[0] == 'M' && u[1] == 'S') {
            return (int)j;
        }
        if (cat == FROST_CATEGORY_MODULATION && u[0] == 'H' && u[1] == 'Z') {
            return (int)j;
        }
    }
    return -1;
}
/* 2026-12-20: a tail delay beside a ring owner (engine/metadata.h frost_ring_tail_ok): the longest
 * TIME it plays, in ms, from the chain and the owner's QUALITY as the editor holds them; 0 when it
 * is not capped. TIME keeps its full range and the stored value; the screen shows the cap with MAX,
 * and a tap halves to fit. */
#define TAIL_RATE 480u /* 48 kHz */
static unsigned tail_cap_ms(unsigned slot)
{
    unsigned i;
    unsigned t = editor.types[slot];
    unsigned o = FROST_SLOT_COUNT;
    unsigned delays = 0;
    unsigned q;
    unsigned most;
    unsigned ms;
    unsigned st = 0;
    unsigned duck = 0;
    float qv = 0.0f;
    const FrostControlEffect *e;
    if (slot >= FROST_SLOT_COUNT || !frost_ring_tail_ok(t)) {
        return 0;
    }
    /* option 2: a DUCKVERB that plays from the reverb memory is not on the ring (engine/chain.h
     * frost_ring_bind); 2026-12-24: nor HAVOC there (engine/metadata.h frost_ring_front) */
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        st = frost_ring_step(st, editor.types[i]);
    }
    st = frost_ring_front(st);
    if (st == 1u) {
        duck = FROST_DUCKVERB;
    } else if (st == 3u) {
        duck = FROST_HAVOC;
    } else {
        duck = FROST_EMPTY;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (frost_type_is_delay(editor.types[i])) {
            if (editor.types[i] == duck) {
                duck = FROST_EMPTY;
                continue;
            }
            ++delays;
            if (i != slot) {
                o = i;
            }
        }
    }
    if (delays != 2u || o == FROST_SLOT_COUNT || !frost_ring_owner_ok(editor.types[o])) {
        return 0;
    }
    q = frost_ring_owner_q(editor.types[o]);
    if (q < FROST_PARAMETERS) {
        qv = (float)editor_integer(&editor, o, q);
    }
    most =
        frost_ring_tail_most(t, frost_ring_tail_len(t, frost_ring_tail_start(editor.types[o], qv)));
    /* TAPE STD: 11,025 Hz core, else 22,050 */
    if (t == FROST_TAPE && editor_integer(&editor, slot, 7u) == 1) {
        ms = most * 40u / TAIL_RATE;
    } else {
        ms = most * 20u / TAIL_RATE;
    }
    e = frost_control_find(t);
    i = frost_ring_tail_time_p(t);
    return e && i < e->count && (int)ms < e->p[i].maximum ? ms : 0u;
}
/* Delay time / modulation period for a beat: 1/4, dotted 1/8 (3/4) or 1/8 (1/2). */
static unsigned tap_period(unsigned beat)
{
    unsigned n = tap_note_now();
    if (n == 1u) {
        return beat * 3u / 4u;
    }
    if (n == 2u) {
        return beat / 2u;
    }
    return beat;
}
static void tap_apply(unsigned slot, unsigned beat, uint32_t now)
{
    int j = tap_param(editor.types[slot]);
    int v;
    const Parameter *p;
    unsigned period = tap_period(beat);
    if (j < 0 || !period) {
        return;
    }
    p = &frost_control_find(editor.types[slot])->p[j];
    /* REVERSE: a note value that fits TIME (a slow beat's half, a fast beat's double) rather than a
     * clamp off the beat */
    if (editor.types[slot] == FROST_REVERSE) {
        while (period > (unsigned)p->maximum) {
            period /= 2u;
        }
        while (period < (unsigned)p->minimum) {
            period *= 2u;
        }
    }
    /* a tail delay beside a reverb: the note value that fits its room (a quarter becomes an
     * eighth), on the beat */
    {
        unsigned cap =
            (unsigned)j == frost_ring_tail_time_p(editor.types[slot]) ? tail_cap_ms(slot) : 0u;
        while (cap && period > cap && period >= 2u * (unsigned)p->minimum) {
            period /= 2u;
        }
    }
    /* the delay memory is shorter at 48 kHz (459 ms): a beat that does not fit plays as its half,
     * not off the beat */
    if (p->unit[0] == 'M') {
        while (period > (unsigned)p->maximum && period >= 2u * (unsigned)p->minimum) {
            period /= 2u;
        }
    }
    v = p->unit[0] == 'M' ? (int)period
                          : (int)((1000u * (unsigned)p->scale + period / 2u) / period);
    if (v < p->minimum) {
        v = p->minimum;
    }
    if (v > p->maximum) {
        v = p->maximum;
    }
    if (editor_queue_parameter(&editor, slot, (unsigned)j, v)) {
        changed = 1;
        tap_beat[slot] = beat;
        tap_value[slot] = v;
        tap_phase[slot] = now;
    }
}
/* Global tap: one beat sets the tempo control of every tempo block in the
 * chain (footswitch with TAP TARGET GLOBAL, MIDI CC 85 and MIDI Clock). */
static void tap_apply_all(unsigned beat, uint32_t now)
{
    unsigned slot;
    for (slot = 0; slot < FROST_SLOT_COUNT; ++slot) {
        tap_apply(slot, beat, now);
    }
}
static void tap_press(uint32_t now)
{
    unsigned ms;
    if (!tap_mode || tap_slot != selected) {
        tap_mode = 1;
        tap_slot = selected;
        tap_count = 0;
        tap_mark = 0;
        tap_beat_now = 0;
    }
    ms = now - tap_mark;
    if (tap_mark && ms >= 200u && ms <= 2000u) {
        unsigned n = tap_count < 3u ? tap_count : 3u;
        if (tap_count && (ms * 10u < tap_beat_now * 6u || ms * 10u > tap_beat_now * 14u)) {
            /* an outlier restarts */
            tap_beat_now = ms;
            tap_count = 1;
        } else {
            tap_beat_now = tap_count ? (tap_beat_now * n + ms) / (n + 1u) : ms;
            ++tap_count;
        }
        if (tap_target_now()) {
            tap_apply_all(tap_beat_now, now);
        } else {
            tap_apply(tap_slot, tap_beat_now, now);
        }
    } else if (tap_mark) {
        tap_count = 0;
    }
    tap_mark = now;
    tap_until = now + FROST_TAP_TIMEOUT_MS;
    ++generation;
}
/* The beat to flash for `slot` in ms (0 = none): the tapped beat while the
 * value is still the tapped one, otherwise the control's own period. */
static unsigned tap_flash_beat(unsigned slot)
{
    int j = tap_param(editor.types[slot]);
    int v;
    const Parameter *p;
    if (j < 0) {
        return 0;
    }
    p = &frost_control_find(editor.types[slot])->p[j];
    v = editor_integer(&editor, slot, (unsigned)j);
    if (tap_beat[slot] && v == tap_value[slot]) {
        return tap_beat[slot];
    }
    if (v <= 0) {
        return 0;
    }
    return p->unit[0] == 'M' ? (unsigned)v
                             : (1000u * (unsigned)p->scale + (unsigned)v / 2u) / (unsigned)v;
}
/* IR names for the logos and lists: read from flash (a group CRC check each), so a few are cached,
 * direct-mapped by index, and dropped whenever any flash file changes (files_epoch). Uppercase,
 * font-safe, 10 letters. */
#define NAME_CACHE 8u
static struct {
    unsigned epoch;
    uint8_t index;
    uint8_t state;
    char name[11];
} name_cache[NAME_CACHE];
static const char *list_notice; /* a refusal shown in the list's title until the next move */
static unsigned list_pos;       /* cursor row of NAM_LIST / IR_LIST */
static char name_clean(char ch)
{
    if (ch >= 'a' && ch <= 'z') {
        ch = (char)(ch - 'a' + 'A');
    }
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' ||
        ch == '.' || ch == '/' || ch == ':' || ch == '+') {
        return ch;
    }
    return '*';
}
/* 1 = an IR is stored at `index` and its name is in `out`; 0 = empty slot. */
static int stored_name(unsigned index, char out[11])
{
    unsigned s = index % NAME_CACHE;
    unsigned n;
    if (name_cache[s].state && name_cache[s].epoch == files_epoch && name_cache[s].index == index) {
        for (n = 0; n < 11u; ++n) {
            out[n] = name_cache[s].name[n];
        }
        return name_cache[s].state == 1u;
    } else {
        char raw[17];
        unsigned ok = 0;
        uint32_t crc;
        uint32_t a;
        const volatile uint8_t *q;
        raw[0] = 0;
        a = store_ir_record(index, &crc);
        if (a) {
            q = FROST_FILE_AT(a);
            for (n = 0; n < 16u && q[n]; ++n) {
                raw[n] = (char)q[n];
            }
            raw[n] = 0;
            ok = 1;
        }
        n = 0;
        if (ok) {
            for (; raw[n] && n < 10u; ++n) {
                out[n] = name_clean(raw[n]);
            }
            while (n && out[n - 1u] == ' ') {
                --n;
            }
            if (!n) {
                const char *u = "UNNAMED";
                for (; u[n]; ++n) {
                    out[n] = u[n];
                }
            }
        }
        out[n] = 0;
        name_cache[s].epoch = files_epoch;
        name_cache[s].index = (uint8_t)index;
        name_cache[s].state = ok ? 1u : 2u;
        for (n = 0; n < 11u; ++n) {
            name_cache[s].name[n] = out[n];
        }
        return (int)ok;
    }
}
/* The name of NAM model `row` (kind 0) or of cab `row` (kind 1: 0 = built in, k = user IR k-1):
 * "DEFAULT" / "EMPTY" for an empty slot. Returns 1 when something is there (or it is row 0). */
static unsigned pick_name(unsigned kind, unsigned row, char out[11])
{
    const char *t;
    unsigned i;
    unsigned have;
    if (kind != 1u) {
        /* native files: NAM models (0 = none) and the cab a NAM of an old full preset has (kind 2:
         * none, built in) */
        if (!row) {
            t = "NONE";
            have = 1u;
        } else if (kind == 2u) {
            t = "BUILT-IN";
            have = 1u;
        } else {
            have = frost_store_crc(FROST_STORE_CAPTURE, row) != 0u;
            t = have ? frost_store_name(FROST_STORE_CAPTURE, row) : "EMPTY";
        }
        for (i = 0; t[i] && i < 10u; ++i) {
            out[i] = name_clean(t[i]);
        }
        while (i && out[i - 1u] == ' ') {
            --i;
        }
        out[i] = 0;
        return have;
    }
    if (row == 0u) {
        t = "BUILT-IN";
        have = 1u;
    } else {
        have = (unsigned)stored_name(row - 1u, out);
        if (have) {
            return 1u;
        }
        t = "EMPTY";
    }
    for (i = 0; t[i]; ++i) {
        out[i] = t[i];
    }
    out[i] = 0;
    return have;
}
/* One list row: "NN NAME". */
static unsigned pick_row(unsigned kind, unsigned row, char out[24])
{
    char name[11];
    unsigned i;
    unsigned n = 0;
    unsigned have = pick_name(kind, row, name);
    out[n++] = (char)('0' + row / 10u % 10u);
    out[n++] = (char)('0' + row % 10u);
    out[n++] = ' ';
    for (i = 0; name[i]; ++i) {
        out[n++] = name[i];
    }
    out[n] = 0;
    return have;
}
static unsigned list_kind(void)
{
    if (view == NAM_LIST) {
        return 0u;
    }
    return editor.types[selected] == FROST_NAM ? 2u : 1u;
}
/* + BACK */
static unsigned list_total(void)
{
    unsigned kind = list_kind();
    if (kind == 0u) {
        return FROST_CAPTURE_SLOTS + 2u;
    }
    if (kind == 2u) {
        return 3u;
    }
    return FROST_IR_SLOTS + 2u;
}
static void list_open(unsigned kind, unsigned row)
{
    view = kind ? IR_LIST : NAM_LIST;
    list_pos = row;
    list_notice = 0;
}
/* Heavy letters for STOMP: the font at `scale` with every dot one pixel wider and taller, so the
 * strokes are thick. */
static void text_heavy_adv(int x, int y, const char *str, uint16_t color, int scale, int adv)
{
    for (; *str; x += adv) {
        unsigned c = (unsigned char)*str++;
        unsigned col;
        unsigned row;
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        if (c < 32 || c > 90) {
            continue;
        }
        for (col = 0; col < 5; ++col) {
            for (row = 0; row < 7; ++row) {
                if (frost_font[c - 32][col] & (1u << row)) {
                    rect(x + (int)col * scale, y + (int)row * scale, scale + 1, scale + 1, color);
                }
            }
        }
    }
}
static void text_heavy(int x, int y, const char *str, uint16_t color, int scale)
{
    text_heavy_adv(x, y, str, color, scale, 6 * scale + 1);
}
static void text_heavy_center(int y, const char *str, uint16_t color, int scale)
{
    text_heavy((160 - ((int)length(str) * (6 * scale + 1) - 1)) / 2, y, str, color, scale);
}
#include "fx_icons.h" /* the website's pictograms, 48 x 48, one bit a pixel */
static void __attribute__((unused)) fx_icon(int x, int y, unsigned type, uint16_t color)
{
    unsigned r;
    unsigned c;
    if (type >= sizeof frost_fx_icons / sizeof frost_fx_icons[0]) {
        return;
    }
    for (r = 0; r < FROST_FX_ICON_SIZE; ++r) {
        for (c = 0; c < FROST_FX_ICON_SIZE; ++c) {
            if (frost_fx_icons[type][r * 6u + (c >> 3)] & (0x80u >> (c & 7u))) {
                pixel(x + (int)c, y + (int)r, color);
            }
        }
    }
}
#include "chain_view.h" /* text_big, text_bold, rounded blocks, SIGNAL CHAIN views */
#include "knob_view.h"  /* block settings as knobs */
#include "gear_art.h"
/* Font scaled by an integer factor (5x7 glyphs, 6-pixel advance). */
static void text_center(int y, const char *str, uint16_t color, int scale)
{
    text_big((160 - (int)length(str) * 6 * scale + scale) / 2, y, str, color, scale);
}
enum { GEQ_GAIN, GEQ_FREQUENCY, GEQ_Q, GEQ_SHAPE };
enum { GEQ_SHELVES_CUSTOM = 4 };
static const char *const global_eq_shape_names[] = {"LOW", "HIGH"};
static const char *const global_eq_shelves_names[] = {"0", "1", "2", "3", "CUSTOM"};

static unsigned global_eq_shelves(void)
{
    static const unsigned choices[] = {
        0, 1, GEQ_SHELVES_CUSTOM, GEQ_SHELVES_CUSTOM, GEQ_SHELVES_CUSTOM, 2, GEQ_SHELVES_CUSTOM, 3};
    unsigned mask = 0;
    for (unsigned i = 0; i < 3u; ++i) {
        if (globals.eq[i].shape != FROST_GLOBAL_EQ_BELL) {
            mask |= 1u << i;
        }
    }
    return choices[mask];
}

static void global_eq_set_shelves(unsigned shelves)
{
    for (unsigned i = 0; i < 3u; ++i) {
        FrostGlobalEqBand *band = globals.eq + i;
        if (!frost_peq_is_shelf(shelves, i)) {
            band->shape = FROST_GLOBAL_EQ_BELL;
        } else if (band->shape == FROST_GLOBAL_EQ_BELL) {
            band->shape = i == 2u ? FROST_GLOBAL_EQ_HIGH : FROST_GLOBAL_EQ_LOW;
        }
    }
}

static const char *const global_eq_names[][3] = {{"B1 GAIN", "B2 GAIN", "B3 GAIN"},
                                                 {"B1 FREQ", "B2 FREQ", "B3 FREQ"},
                                                 {"B1 Q", "B2 Q", "B3 Q"},
                                                 {"B1 SHELF", "B2 SHELF", "B3 SHELF"}};

static int global_eq_control(unsigned row, unsigned *band, unsigned *field)
{
    static const unsigned first[] = {SET_EQ_BASS, SET_EQ_F1, SET_EQ_Q1};
    for (unsigned i = 0; i < sizeof first / sizeof first[0]; ++i) {
        if (row - first[i] >= 3u) {
            continue;
        }
        *band = row - first[i];
        *field = i == GEQ_Q && globals.eq[*band].shape != FROST_GLOBAL_EQ_BELL ? GEQ_SHAPE : i;
        return 1;
    }
    return 0;
}

static Parameter global_eq_parameter(unsigned band, unsigned field)
{
    static const Parameter desc[] = {
        {0, "DB", FROST_GLOBAL_EQ_GAIN_MIN, FROST_GLOBAL_EQ_GAIN_MAX, 1, 0, 10, 0},
        {0, "HZ", 20, 18000, 10, 0, 1, 0},
        {0, "", 25, 1000, 5, 71, 100, 0},
        {0,
         "",
         FROST_GLOBAL_EQ_LOW,
         FROST_GLOBAL_EQ_HIGH,
         1,
         FROST_GLOBAL_EQ_LOW,
         1,
         global_eq_shape_names}};
    Parameter p = desc[field];
    p.name = global_eq_names[field][band];
    return p;
}

static int global_eq_value(unsigned band, unsigned field)
{
    const FrostGlobalEqBand *b = globals.eq + band;
    switch (field) {
    case GEQ_GAIN:
        return b->gain_ddb;
    case GEQ_FREQUENCY:
        return b->hz;
    case GEQ_Q:
        return b->q;
    default:
        return b->shape;
    }
}

static void global_eq_set_value(unsigned band, unsigned field, int value)
{
    FrostGlobalEqBand *b = globals.eq + band;
    switch (field) {
    case GEQ_GAIN:
        b->gain_ddb = (int8_t)value;
        break;
    case GEQ_FREQUENCY:
        b->hz = (uint16_t)value;
        break;
    case GEQ_Q:
        b->q = (uint16_t)value;
        break;
    default:
        b->shape = (uint8_t)value;
        break;
    }
}
static void settings_value(unsigned row, char out[24])
{
    unsigned band;
    unsigned field;
    if (global_eq_control(row, &band, &field)) {
        const Parameter p = global_eq_parameter(band, field);
        eq_formatted(out, &p, global_eq_value(band, field));
        return;
    }
    if (row == SET_EQ_POWER || row == SET_EQ_SHELVES) {
        const char *value;
        if (row == SET_EQ_POWER) {
            value = globals.eq_enabled ? "ON" : "OFF";
        } else {
            value = global_eq_shelves_names[global_eq_shelves()];
        }
        char *at = out;
        while (*value) {
            *at++ = *value++;
        }
        *at = 0;
        return;
    }
    char *q = out;
    unsigned n;
    switch (row) {
    case SET_IN_GAIN:
        n = (unsigned)(globals.in_gain_db < 0 ? -globals.in_gain_db : globals.in_gain_db);
        *q++ = globals.in_gain_db < 0 ? '-' : '+';
        q = number(q, n);
        *q++ = ' ';
        *q++ = 'D';
        *q++ = 'B';
        *q = 0;
        break;

    case SET_OUT_LEVEL:
        q = number(q, globals.out_level);
        *q++ = '%';
        *q = 0;
        break;
    case SET_OUT_MODE: {
        const char *t;
        if (globals.out_mode == 2u) {
            t = "BALANCED";
        } else {
            t = globals.out_mode ? "STEREO" : "MONO";
        }
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case FROST_SET_BYPASS_TYPE: {
        const char *t = globals.analog_bypass ? "TRUE" : "DIGITAL";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_CAB: {
        const char *t = globals.cab_override ? "ON" : "OFF";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_DIRECT_MONITOR: {
        const char *t = direct_monitor_now() ? "ON" : "OFF";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_USB_REC: {
        const char *t = globals.usb_rec ? "WET+DRY" : "STEREO";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_INSTRUMENT: {
        const char *t = globals.bass_input ? "BASS" : "GTR";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_BLUETOOTH: {
        const char *t = globals.bluetooth ? "ON" : "OFF";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case FROST_SET_ARTWORK: {
        const char *t = globals.artwork_off ? "OFF" : "ON";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_BRIGHT:
        q = number(q, globals.brightness);
        *q++ = '%';
        *q = 0;
        break;
    case SET_HOME: {
        const char *t = globals.home == FROST_HOME_PEDALBOARD ? "PEDALBOARD"
                        : globals.home == HOME_STOMP          ? "STOMP"
                                                              : "CHAIN";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_LIST: {
        const char *t = globals.list_mode == LIST_SETLIST ? "SETLIST" : "PRESETS";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_LOOP: {
        const char *t = globals.set_loop == LOOP_SETLIST ? "SETLIST" : "SONG";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_HOLD: {
        const char *t;
        if (globals.home == FROST_HOME_PEDALBOARD || globals.footswitch_ctl == FROST_FOOT_BYPASS) {
            t = "TUNER";
        } else if (globals.foot_hold == HOLD_SONG) {
            t = "SONG";
        } else {
            t = globals.foot_hold ? "BACK" : "TUNER";
        }
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_FIRMWARE: {
        const char *t = "FROST";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_VERSION: {
        const char *t = FROST_FIRMWARE_TEXT;
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_TAP_NOTE: {
        const char *t;
        if (tap_note_now() == 1u) {
            t = "DOTTED 1/8";
        } else {
            t = tap_note_now() == 2u ? "1/8" : "1/4";
        }
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_TEMPO_LIGHT: {
        const char *t = globals.tempo_light ? "ON" : "OFF";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_TAP_TEMPO: {
        const char *t = tap_tempo_on() ? "ON" : "OFF";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_FOOTSWITCH: {
        const char *t;
        if (globals.home == FROST_HOME_PEDALBOARD) {
            t = "SELECTED";
        } else if (globals.footswitch_ctl == FROST_FOOT_BYPASS) {
            t = "BYPASS";
        } else if (globals.home == HOME_STOMP) {
            t = "SELECTED";
        } else if (globals.footswitch_ctl == FOOT_AB) {
            t = "A/B";
        } else {
            t = globals.footswitch_ctl == FOOT_CTL ? "CTL" : "SELECTED";
        }
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_TAP_TARGET: {
        const char *t = tap_target_now() ? "GLOBAL" : "SELECTED";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_LED_ON: {
        const char *t = led_on_names[globals.led_on];
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_LED_OFF: {
        const char *t = led_off_names[globals.led_off];
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    case SET_CHAIN: {
        const char *t;
        if (globals.chain_size == 0u) {
            t = "SMALL";
        } else {
            t = globals.chain_size == 2u ? "LARGE" : "MEDIUM";
        }
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        break;
    }
    default:
        *q = 0;
    }
}
/* Row i of a menu as shown: SIGNAL CHAIN (the chain grid size) and FOOTSWITCH (BLOCK / CTL) act
 * only in the CHAIN home, so both are hidden while HOME is STOMP (2026-12-10, 2026-12-14). */
static unsigned settings_at(unsigned menu, unsigned i)
{
    unsigned k;
    for (k = 0; k < sizeof settings_menus[menu] && settings_menus[menu][k] != 255u; ++k) {
        if (settings_menus[menu][k] == SET_CHAIN && globals.home != HOME_CHAIN) {
            continue;
        }
        if (!i--) {
            return settings_menus[menu][k];
        }
    }
    return 255u;
}
static unsigned settings_count(unsigned menu)
{
    unsigned n = 0;
    while (settings_at(menu, n) != 255u) {
        ++n;
    }
    return n;
}
static unsigned settings_entry(void)
{
    return settings_at(settings_menu, settings_pos);
}
static void settings_select(unsigned menu, unsigned pos)
{
    settings_menu = menu;
    settings_pos = pos;
    settings_row = settings_entry() < SET_ROWS ? settings_entry() : SET_BACK;
}
/* Lists (presets, effect picker): no hint line at the bottom; the title row, and an error message
 * in its place. */
#define LIST_ALERT COLOR(240, 212, 82)
static void list_title(const char *title, const char *message)
{
    const char *t = message ? message : title;
    uint16_t c = message ? LIST_ALERT : INK;
    if ((int)length(t) * 7 <= 150) {
        text_bold(5, 3, t, c);
    } else {
        text(5, 3, t, c);
    }
    line(4, 12, 155, 12, WIRE);
}
/* `s` cut to the letters of the big font (11 px each) that fit in `room` px; trailing spaces
 * dropped. */
static const char *fit_tag(const char *s, int room, char out[24])
{
    int k;
    for (k = 0; k < 23 && s[k] && (k + 1) * 11 - 1 <= room; ++k) {
        out[k] = s[k];
    }
    while (k && out[k - 1] == ' ') {
        --k;
    }
    out[k] = 0;
    return out;
}
/* Row `n` (0..2) of a list: three rows 21 px apart, always in the big font (14 px letters): names
 * are written short for it (screen_name) and anything still too long is cut; `mark` puts a star on
 * the right (the playing preset, the loaded model). */
static void
list_row(unsigned n, const char *s, uint16_t color, unsigned selected_row, unsigned mark)
{
    int y = 18 + (int)n * 21;
    char cut[24];
    if (selected_row) {
        rect(3, y - 3, 154, 20, SELECTION);
        text_tag(4, y, ">", FOCUS);
    }
    int room = mark ? 142 - 16 : 155 - 16; /* less room with the star */
    text_tag(16, y, fit_tag(s, room, cut), color);
    if (mark) {
        text_tag(145, y, "*", FOCUS);
    }
}
/* Settings rows: the label and its value side by side in the big font, so both are written short
 * for the screen (the setting itself is unchanged); `arrow` marks a submenu. */
static unsigned same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static const char *short_value(const char *v)
{
    static const char *const from[] = {"SELECTED",
                                       "GLOBAL",
                                       "DOTTED 1/8",
                                       "PREV PART",
                                       "DIM RED",
                                       "DIM BLUE",
                                       "DIM WHITE",
                                       "DIM EFFECT",
                                       "PEDALBOARD"};
    static const char *const to[] = {
        "BLOCK", "ALL", "1/8 DOT", "PREV", "RED", "BLUE", "WHITE", "EFFECT", "BOARD"};
    unsigned i;
    for (i = 0; i < sizeof from / sizeof from[0]; ++i) {
        if (same(v, from[i])) {
            return to[i];
        }
    }
    return v;
}
static void setting_line(unsigned n,
                         const char *label,
                         const char *value,
                         unsigned selected_row,
                         unsigned focus,
                         unsigned arrow,
                         unsigned eq_value)
{
    int y = 18 + (int)n * 21;
    int lw;
    char a[24];
    char b[24];
    if (selected_row) {
        rect(3, y - 3, 154, 20, SELECTION);
        text_tag(4, y, ">", FOCUS);
    }
    fit_tag(label, arrow ? 126 : 139, a);
    text_tag(16, y, a, INK);
    lw = (int)length(a) * 11 - 1;
    if (arrow) {
        text_tag(145, y, ">", INK);
    } else if (value && value[0]) {
        if (eq_value) {
            text(155 - (int)length(value) * 6, y + 3, value, focus ? FOCUS : INK);
        } else {
            fit_tag(short_value(value), 155 - (16 + lw + 8), b);
            text_tag(155 - ((int)length(b) * 11 - 1), y, b, focus ? FOCUS : INK);
        }
    }
}
/* The LIST cards' name (2026-12-05, design V2): the heavy font stretched, kx wide and ky tall a dot
 * (each dot one pixel more both ways), so a name fills its box; ky may be up to 2 more than kx. */
static void text_stretch(int x, int y, const char *str, uint16_t color, int kx, int ky)
{
    for (; *str; x += 6 * kx + 1) {
        unsigned c = (unsigned char)*str++;
        unsigned col;
        unsigned row;
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        if (c < 32 || c > 90) {
            continue;
        }
        for (col = 0; col < 5; ++col) {
            for (row = 0; row < 7; ++row) {
                if (frost_font[c - 32][col] & (1u << row)) {
                    rect(x + (int)col * kx, y + (int)row * ky, kx + 1, ky + 1, color);
                }
            }
        }
    }
}
static void stretch_fit(int n, int w, int h, int *kx, int *ky)
{
    int k;
    for (k = 6; k > 1; --k) {
        if (n * (6 * k + 1) - 1 <= w) {
            break;
        }
    }
    *kx = k;
    *ky = k;
    while (*ky < k + 2 && 7 * (*ky + 1) + 1 <= h) {
        ++*ky;
    }
    while (*ky > 1 && 7 * *ky + 1 > h) {
        --*ky;
    }
}
/* A name centred in (x, y, w, h) as big as it can be: on one line, or on two split at the most even
 * space when that is bigger. */
static void __attribute__((unused))
card_name(int x, int y, int w, int h, const char *name, uint16_t c)
{
    char l1[17];
    char l2[17];
    int m = (int)length(name);
    int k;
    int cut = -1;
    int best = 99;
    int kx;
    int ky;
    int kx2 = 0;
    int ky2 = 0;
    for (k = 0; k < m; ++k) {
        if (name[k] == ' ') {
            int a = k;
            int b = m - k - 1;
            int d = a > b ? a - b : b - a;
            if (d < best) {
                best = d;
                cut = k;
            }
        }
    }
    stretch_fit(m, w, h, &kx, &ky);
    if (cut > 0) {
        for (k = 0; k < cut && k < 16; ++k) {
            l1[k] = name[k];
        }
        l1[k] = 0;
        for (k = 0; k < 16 && name[cut + 1 + k]; ++k) {
            l2[k] = name[cut + 1 + k];
        }
        l2[k] = 0;
        {
            int n = (int)length(l1) > (int)length(l2) ? (int)length(l1) : (int)length(l2);
            stretch_fit(n, w, (h - 3) / 2, &kx2, &ky2);
        }
    }
    if (kx2 * ky2 > kx * ky) {
        int lh = 7 * ky2 + 1;
        int top = y + (h - 2 * lh - 3) / 2;
        text_stretch(x + (w - ((int)length(l1) * (6 * kx2 + 1) - 1)) / 2, top, l1, c, kx2, ky2);
        text_stretch(
            x + (w - ((int)length(l2) * (6 * kx2 + 1) - 1)) / 2, top + lh + 3, l2, c, kx2, ky2);
    } else {
        text_stretch(
            x + (w - (m * (6 * kx + 1) - 1)) / 2, y + (h - (7 * ky + 1)) / 2, name, c, kx, ky);
    }
}
/* The big names of the full-screen cards (STOMP, the preset card, the DSP LIMIT and TAP TEMPO
 * screens; 2026-12-06): one size for all, letters 4 x 4 at normal proportions, centred in (x, y, w,
 * h) on two lines split at the most even space (one line for a single word). A line too long for
 * that (over six letters) takes the next smaller normal size, 3 x 3 and so on, never stretched.
 * mark=1 ends the name with a '*' of the same size (STOMP: the effect has its own footswitch mode,
 * 2026-12-08); it counts as one more letter of the last line. 2026-12-12: a name with no space too
 * long for 3 x 3 on one line (over eight letters) splits after a sign instead (FREEZE& / SATURATE),
 * and one of twelve or more letters with no sign either, in half: never the 1 x 1 letters. */
static void stomp_name_mark(int x, int y, int w, int h, const char *name, uint16_t c, int mark)
{
    char l1[17];
    char l2[18];
    int m = (int)length(name);
    int k;
    int cut = -1;
    int best = 99;
    int n;
    int adv;
    int lh;
    int n2;
    int skip = 1;
    for (k = 0; k < m; ++k) {
        if (name[k] == ' ') {
            int a = k;
            int b = m - k - 1;
            int d = a > b ? a - b : b - a;
            if (d < best) {
                best = d;
                cut = k;
            }
        }
    }
    if (cut < 0 && m + mark > 8) {
        skip = 0; /* the sign stays at the end of the first line */
        for (k = 2; k < m; ++k) {
            char q = name[k - 1];
            if (q == '&' || q == '-' || q == '/' || q == '+' || q == '.' || q == ',' || q == ':') {
                int d = 2 * k > m ? 2 * k - m : m - 2 * k;
                if (d < best) {
                    best = d;
                    cut = k;
                }
            }
        }
        if (cut < 0 && m + mark > 11) {
            cut = (m + 1) / 2;
        }
    }
    if (cut > 0) {
        for (k = 0; k < cut && k < 16; ++k) {
            l1[k] = name[k];
        }
        l1[k] = 0;
        for (k = 0; k < 16 && name[cut + skip + k]; ++k) {
            l2[k] = name[cut + skip + k];
        }
        l2[k] = 0;
    } else {
        for (k = 0; k < 16 && name[k]; ++k) {
            l2[k] = name[k];
        }
        l2[k] = 0;
    }
    if (mark) {
        n2 = (int)length(l2);
        l2[n2] = '*';
        l2[n2 + 1] = 0;
    }
    n2 = (int)length(l2);
    n = cut > 0 && (int)length(l1) > n2 ? (int)length(l1) : n2;
    for (k = 4; k > 1 && n * (6 * k + 1) - 1 > w; --k)
        ;
    adv = 6 * k + 1;
    lh = 7 * k + 1;
    if (cut > 0) {
        int top = y + (h - 2 * lh - 3) / 2;
        text_stretch(x + (w - ((int)length(l1) * adv - 1)) / 2, top, l1, c, k, k);
        text_stretch(x + (w - (n2 * adv - 1)) / 2, top + lh + 3, l2, c, k, k);
    } else {
        text_stretch(x + (w - (n2 * adv - 1)) / 2, y + (h - lh) / 2, l2, c, k, k);
    }
}
static void stomp_name(int x, int y, int w, int h, const char *name, uint16_t c)
{
    stomp_name_mark(x, y, w, h, name, c, 0);
}
/* One line centred in (x, y, w, h), as big as it fits. */
static void card_line_fit(int x, int y, int w, int h, const char *str, uint16_t c)
{
    int kx;
    int ky;
    int m = (int)length(str);
    stretch_fit(m, w, h, &kx, &ky);
    text_stretch(x + (w - (m * (6 * kx + 1) - 1)) / 2, y + (h - (7 * ky + 1)) / 2, str, c, kx, ky);
}
/* The song card's colours (2026-12-05, option 2): a colour a song, round the setlist order so
 * neighbours differ, and a colour a kind of part, learnt by sight: INTRO blue, VERSE green, CHORUS
 * red, SOLO yellow, BRIDGE purple, OUTRO grey (a name that starts with the word, as "VERSE 2",
 * counts); other parts take a song colour by their place. */
static const uint32_t song_rgb[6] = {
    0xFFAE1Fu, 0x1FD6C2u, 0xF25CCBu, 0x9C7BFFu, 0xFF6A2Bu, 0xB8DC2Eu};
static uint16_t rgb_color(uint32_t v)
{
    return COLOR((v >> 16) & 255u, (v >> 8) & 255u, v & 255u);
}
static uint16_t part_color(const char *name, unsigned index)
{
    static const char *const words[6] = {"INTRO", "VERSE", "CHORUS", "SOLO", "BRIDGE", "OUTRO"};
    static const uint32_t rgb[6] = {
        0x3D8EFFu, 0x48D878u, 0xFF4545u, 0xF0D452u, 0x9C7BFFu, 0xA9B6CCu};
    unsigned w;
    unsigned k;
    for (w = 0; w < 6u; ++w) {
        for (k = 0; words[w][k] && name[k] == words[w][k]; ++k) {
        }
        if (!words[w][k] && (name[k] == 0 || name[k] == ' ')) {
            return rgb_color(rgb[w]);
        }
    }
    return rgb_color(song_rgb[(index + 3u) % 6u]);
}
#include "eq_view.h"
/* RGB565 palette: black/white text has at least 4.5:1 contrast after quantization.
 * Match the capability-negotiated Studio palette, in the same order. */
typedef struct {
    const char *name;
    uint16_t bg;
    uint16_t ink;
} FrostPresetColor;
static const FrostPresetColor preset_colors[FROST_PRESET_COLORS] = {
    {"DEFAULT", COLOR(236, 230, 214), COLOR(0, 0, 0)},
    {"BLACK", COLOR(14, 14, 14), COLOR(255, 255, 255)},
    {"NAVY", COLOR(22, 44, 86), COLOR(255, 255, 255)},
    {"BLUE", COLOR(25, 85, 193), COLOR(255, 255, 255)},
    {"SKY", COLOR(116, 201, 249), COLOR(0, 0, 0)},
    {"TEAL", COLOR(15, 100, 98), COLOR(255, 255, 255)},
    {"MINT", COLOR(105, 230, 175), COLOR(0, 0, 0)},
    {"GREEN", COLOR(25, 105, 52), COLOR(255, 255, 255)},
    {"YELLOW", COLOR(245, 215, 67), COLOR(0, 0, 0)},
    {"GOLD", COLOR(220, 163, 56), COLOR(0, 0, 0)},
    {"ORANGE", COLOR(245, 135, 51), COLOR(0, 0, 0)},
    {"RED", COLOR(174, 30, 40), COLOR(255, 255, 255)},
    {"PINK", COLOR(245, 147, 190), COLOR(0, 0, 0)},
    {"PURPLE", COLOR(96, 48, 155), COLOR(255, 255, 255)},
    {"LAVENDER", COLOR(188, 159, 240), COLOR(0, 0, 0)},
    {"WHITE", COLOR(255, 255, 255), COLOR(0, 0, 0)},
};
static unsigned preset_color_available(void)
{
    return board_mode() && store_color_record(preset_choice);
}
static int preset_color_busy(uint32_t now)
{
    return !boot_load_done || factory_stage || store_job.step || save_running() ||
           capture_client.state || preset_client.state || ir_file_client.state ||
           ir_file_client.recover ||
           (files_host_written && (uint32_t)(now - files_host_write_ms) < FROST_STORE_GUARD_MS);
}
static int preset_color_save(unsigned preset, unsigned color, uint32_t expected, uint32_t now)
{
    unsigned old = store_preset_color(preset);
    if (preset_color_busy(now) || !store_color_preset(preset, color, expected, now)) {
        return 0;
    }
    if (old != color) {
        /* A new metadata write replaces the previous save result. The background
         * writer will latch a fresh error if this attempt fails. */
        capture_client.error = 0;
        capture_client.reason = CAPTURE_REASON_NONE;
        capture_client.retries = 0;
        save_writing = preset;
        ++generation;
    }
    return 1;
}
static void render_stage2b(const char *message)
{
    static const char *const labels[] = {
        "INPUT GAIN",        "OUTPUT LEVEL",  "OUTPUT MODE",     "CAB OVERRIDE",
        "BRIGHTNESS",        "HOME SCREEN",   "FOOTSWITCH HOLD", "VERSION",
        "RESET SETTINGS",    "FACTORY RESET", "GLOBAL BASS",     "GLOBAL MIDDLE",
        "GLOBAL TREBLE",     "TAP NOTE",      "TEMPO LIGHT",     "TAP TEMPO",
        "TAP TARGET",        "BACK",          "FOOTSWITCH",      "FIRMWARE",
        "DIRECT MONITORING", "BLUETOOTH",     "LED ON",          "LED OFF",
        "SIGNAL CHAIN",      "LIST",          "USB RECORDING",   "INSTRUMENT",
        "SETLIST LOOP"};
    static const char *const menus[] = {
        "AUDIO", "DISPLAY", "SYSTEM", "GLOBAL EQ", "TAP TEMPO", "FOOTSWITCH"};
    static const char *const titles[SM_MENUS] = {"GLOBAL SETTINGS",
                                                 "AUDIO",
                                                 "DISPLAY",
                                                 "SYSTEM",
                                                 "AUDIO / GLOBAL EQ",
                                                 "TAP TEMPO",
                                                 "FOOTSWITCH"};
    unsigned i;
    char value[24];
    if (view == SETTINGS_VALUE && global_eq_view_render(settings_row, message)) {
        return;
    }
    if (view == SETTINGS || view == SETTINGS_VALUE) {
        /* three big rows, no hint line; the labels short for the screen (the settings are
         * unchanged) */
        static const char *const shorts[SET_ROWS] = {
            "INPUT",     "OUTPUT",    "MODE",    "CAB OVR", "BRIGHT", "HOME",   "HOLD",
            "VER",       "RESET",     "FACTORY", "BASS",    "MIDDLE", "TREBLE", "NOTE",
            "TEMPO LED", "TAP TEMPO", "TARGET",  "BACK",    "FOOTSW", "FW",     "MONITOR",
            "BLUETOOTH", "LED ON",    "LED OFF", "CHAIN",   "LIST",   "REC",    "INSTR",
            "LOOP",      "B1 FREQ",   "B2 FREQ", "B3 FREQ", "B1 Q",   "B2 Q",   "B3 Q",
            "POWER",     "SHELVES",   "BYPASS",  "ARTWORK"};
        unsigned count = settings_count(settings_menu);
        unsigned first = settings_pos >= 3 ? settings_pos - 2 : 0;
        (void)labels;
        list_title(settings_menu == SM_EQ && global_client.eq_version == 1u ? "EQ / LEGACY"
                                                                            : titles[settings_menu],
                   message);
        for (i = first; i < count && i < first + 3; ++i) {
            unsigned e = settings_at(settings_menu, i);
            if (e >= SE_AUDIO) {
                setting_line(i - first, menus[e - SE_AUDIO], 0, i == settings_pos, 0, 1, 0);
                continue;
            }
            settings_value(e, value);
            unsigned eq_band;
            unsigned field;
            const unsigned eq_value = global_eq_control(e, &eq_band, &field);
            const char *label = eq_value ? global_eq_names[field][eq_band] : shorts[e];
            setting_line(i - first,
                         label,
                         value,
                         i == settings_pos,
                         i == settings_pos && view == SETTINGS_VALUE,
                         0,
                         eq_value);
        }
    } else if (view == SETTINGS_CONFIRM) {
        /* the question in the title (yellow), the answers as big rows */
        unsigned factory = settings_row == SET_FACTORY;
        {
            const char *q;
            if (message) {
                q = message;
            } else if (!factory) {
                q = "SETTINGS TO DEFAULTS?";
            } else {
                q = factory_stage ? "ERASE AMPS AND IRS TOO?" : "ERASE EVERYTHING?";
            }
            if ((int)length(q) * 7 <= 150) {
                text_bold(5, 3, q, LIST_ALERT);
            } else {
                text(5, 3, q, LIST_ALERT);
            }
            line(4, 12, 155, 12, WIRE);
        }
        list_row(0, "CANCEL", INK, !settings_confirm, 0);
        const char *yes;
        if (factory) {
            yes = factory_stage ? "ERASE ALL" : "YES";
        } else {
            yes = "RESET";
        }
        list_row(1, yes, INK, settings_confirm, 0);
    } else if (view == PRESET_HOME) {
        /* LIST (design V2): the preset as a card, its number (and "*" when edited) small at the top
         * left, the DSP load small at the top right, the name centred as big as it fits under them.
         * 2026-12-06: always light, the website's Flat Lite paper (#ECE6D6) with its black ink
         * (#0E0E0E), no longer the first effect's colour. */
        char num[4] = "--";
        char name[17];
        unsigned n;
        const FrostPresetColor *palette =
            &preset_colors[board_mode() ? store_preset_color(current_preset) : 0u];
        const uint16_t card = palette->bg;
        const uint16_t ink = board_mode() ? palette->ink : COLOR(0x0E, 0x0E, 0x0E);
        round_fill(0, 0, 160, 80, 6, card);
        if (current_preset < FROST_PRESETS) {
            num[0] = (char)('0' + (current_preset + 1) / 10);
            num[1] = (char)('0' + (current_preset + 1) % 10);
        } /* an empty slot too: SAVE writes there */
        current_name(name);
        for (n = 0; name[n]; ++n) {
            unsigned c = (unsigned char)name[n];
            if (c >= 'a' && c <= 'z') {
                c -= 32;
            }
            name[n] = (char)(c >= 32 && c <= 90 ? c : '*');
        }
        if (sound_edited()) {
            num[2] = '*';
            num[3] = 0;
        } /* edited since loaded */
        text_bold(5, 3, num, ink);
#ifdef FROST_DSP_USAGE
        {
            char dsp[16];
            const char *d;
            frost_dsp_usage_text(&dsp_usage, dsp);
            d = dsp[0] == 'D' && dsp[3] == ' ' ? dsp + 4 : dsp; /* "DSP 42%" -> "42%" */
            text_bold(156 - ((int)length(d) * 7 - 1), 3, d, ink);
        }
#endif
        if (board_mode()) {
            unsigned status = bypass_status(gp5_ms());
            const char *route = status == FROST_BYPASS_TRUE      ? "TRUE BYPASS"
                                : status == FROST_BYPASS_DIGITAL ? "DIGITAL BYPASS"
                                : status == FROST_BYPASS_UNKNOWN ? "BYPASS UNKNOWN"
                                : status == FROST_BYPASS_CHECKING ||
                                        (global_client.dsp_mode & FROST_GLOBAL_BYPASS) ||
                                        global_client.ana_applied
                                    ? "CHECKING"
                                    : "DSP ACTIVE";
            card_name(4, 12, 152, 53, name, ink);
            text_center(70, route, ink, 1);
        } else {
            stomp_name(4, 12, 152, 66, name, ink); /* 2026-12-06: the same 4 x 4 letters as STOMP */
        }
        if (message) {
            rect(0, 68, 160, 12, BG);
            text(5, 71, message, LIST_ALERT);
        }
    } else if (view == SETLIST_HOME) {
        /* LIST (2026-12-05, option 2): the song's name in a band on top in the song's colour, its
         * part big under it in the part's colour (part_color), both as big as they fit; a missing
         * preset shows in place of the part */
        char name[24];
        uint32_t song = setlist_song(set_order);
        uint32_t part = setlist_part(set_order, set_part);
        const uint16_t ink = BG;
        if (set_picking && (song = setlist_song(set_pick)) != 0) {
            /* picked with PARA, not playing yet: one colour, its place on top and what starts it
             * below */
            char at[12];
            char *q = number(at, set_pick + 1u);
            uint16_t back;
            *q++ = '/';
            q = number(q, set_count);
            *q = 0;
            back = set_pick_error ? COLOR(255, 69, 69) : rgb_color(song_rgb[set_pick % 6u]);
            round_fill(0, 0, 160, 80, 6, back);
            text_bold(6, 4, "SONG", ink);
            text_bold(155 - ((int)length(at) * 7 - 1), 4, at, ink);
            setlist_name(song + 2u, name);
            card_line_fit(6, 16, 148, 42, name, ink);
            {
                const char *t = set_pick_error ? "PRESET MISSING" : "TAP TO START";
                text_bold(80 - ((int)length(t) * 7 - 1) / 2, 66, t, ink);
            }
            if (message) {
                rect(0, 68, 160, 12, BG);
                text(5, 71, message, LIST_ALERT);
            }
        } else if (song && part) {
            uint16_t sc = rgb_color(song_rgb[set_order % 6u]);
            uint16_t back;
            setlist_name(part, name);
            back = set_error ? COLOR(255, 69, 69) : part_color(name, set_part);
            round_fill(0, 0, 160, 80, 6, back);
            round_fill(0, 0, 160, 30, 6, sc);
            rect(0, 20, 160, 10, sc);
            rect(0, 30, 160, 2, BG); /* a dark line keeps close colours apart */
            if (set_error) {
                card_line_fit(6, 35, 148, 41, "PRESET MISSING", ink);
            } else {
                card_line_fit(6, 35, 148, 41, name, ink);
            }
            setlist_name(song + 2u, name);
            card_line_fit(6, 3, 148, 24, name, ink);
            if (message) {
                rect(0, 68, 160, 12, BG);
                text(5, 71, message, LIST_ALERT);
            }
        } else if (setlist_updating()) {
            round_fill(0, 0, 160, 80, 6, COLOR(72, 216, 120));
            text_heavy(6, 20, "UPDATING", ink, 2);
            text_bold(6, 50, "PLEASE WAIT", ink);
        } else {
            round_fill(0, 0, 160, 80, 6, COLOR(72, 216, 120));
            text_heavy(6, 20, "NO SETLIST", ink, 2);
            text_bold(6, 50, "ADD SONGS ON", ink);
            text_bold(6, 62, "THE WEBSITE", ink);
        }
    } else if (view == TUNER) {
        static const char *const names[12] = {
            "C", "C", "D", "D", "E", "F", "F", "G", "G", "A", "A", "B"};
        static const unsigned sharp[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        const uint16_t good = COLOR(72, 216, 120);
        const uint16_t near = COLOR(240, 212, 82);
        unsigned have = tuner_client.have;
        int cents = 0;
        int target = 0;
        int k;
        char ref[8];
        char *q = number(ref, globals.tuner_ref);
        *q++ = 'H';
        *q++ = 'Z';
        *q = 0;
        text(124, 2, ref, tuner_ref_unlocked ? FOCUS : INK);
        if (tuner_ref_unlocked) {
            line(123, 0, 155, 0, FOCUS);
            line(123, 10, 155, 10, FOCUS);
        } else { /* Small closed lock; pressing PARA unlocks reference editing. */
            line(115, 3, 115, 6, WIRE);
            line(119, 3, 119, 6, WIRE);
            line(115, 2, 119, 2, WIRE);
            rect(114, 6, 7, 4, WIRE);
        }
        if (have) {
            int idx = ((tuner_client.note % 12) + 12) % 12;
            int oct = tuner_client.note / 12 - 1;
            unsigned in_tune;
            char o[2] = {0, 0};
            char cs[8];
            unsigned n = 0;
            float half = tuner_client.cents >= 0.0f ? 0.5f : -0.5f; /* rounds to whole cents */
            cents = (int)(tuner_client.cents + half);
            in_tune = cents >= -2 && cents <= 2;
            text_big(66, 13, names[idx], in_tune ? good : INK, 5);
            if (sharp[idx]) {
                int x = 96;
                int y = 14;
                line(x + 2, y, x + 2, y + 12, INK);
                line(x + 6, y, x + 6, y + 12, INK);
                line(x, y + 4, x + 8, y + 3, INK);
                line(x, y + 9, x + 8, y + 8, INK);
            }
            if (oct >= 0 && oct <= 9) {
                o[0] = (char)('0' + oct);
                text_big(97, 34, o, INK, 2);
            }
            if (cents > 0) {
                cs[n++] = '+';
            } else if (cents < 0) {
                cs[n++] = '-';
            }
            q = number(cs + n, (unsigned)(cents < 0 ? -cents : cents));
            *q = 0;
            text_big(4, 23, cs, in_tune ? good : INK, 2);
            text(15, 40, "CT", MUTED);
            /* Arrows point toward the note: flat -> tighten, sharp -> loosen. */
            for (k = 0; k < 9; ++k) {
                line(49 + k,
                     24 + k / 2,
                     49 + k,
                     32 - k / 2,
                     (cents < -2 || in_tune) ? good : SELECTION);
                line(121 - k,
                     24 + k / 2,
                     121 - k,
                     32 - k / 2,
                     (cents > 2 || in_tune) ? good : SELECTION);
            }
            target = cents * 9 / 50;
            if (target < -9) {
                target = -9;
            }
            if (target > 9) {
                target = 9;
            }
            if (!in_tune && !target) {
                target = cents < 0 ? -1 : 1;
            }
        } else {
            text_big(66, 15, "-", MUTED, 5);
        }
        /* Nineteen segments arc upward toward the in-tune centre. Only the
         * measured side lights; silence clears every segment and both arrows. */
        for (k = -9; k <= 9; ++k) {
            int distance = k < 0 ? -k : k;
            int x = 4 + (k + 9) * 8;
            int y = 54 + distance;
            unsigned lit = have && ((k >= 0 && k <= target) || (k <= 0 && k >= target));
            rect(x,
                 y,
                 6,
                 k == 0 ? 17 : 14,
                 lit ? (distance <= 1   ? good
                        : distance <= 5 ? near
                                        : COLOR(240, 120, 48))
                     : SELECTION);
        }
        for (k = 0; k < 4; ++k) {
            line(79 - k, 73 + k, 79 + k, 73 + k, have ? INK : WIRE);
        }
    } else if (chain_head) {
        /* STOMP's first screen: the preset (its name and the DSP load); PARA press opens PRESETS */
        char name[17];
        char l1[16];
        char l2[16];
        unsigned n = 0;
        int k;
        int cut = -1;
        int best = 99;
        int m;
        int h;
        int top;
        current_name(name);
        for (n = 0; name[n]; ++n) {
            unsigned c = (unsigned char)name[n];
            if (c >= 'a' && c <= 'z') {
                c -= 32;
            }
            name[n] = (char)(c >= 32 && c <= 90 ? c : '*');
        }
        if (message) {
            text_bold(5, 3, message, LIST_ALERT);
        } else {
            text_bold(5, 3, "PRESET", INK);
            text_bold(155 - 5 * 7 + 1, 3, "STOMP", INK);
        }
        round_box(3, 15, 154, 63, 5, BG, INK);
        m = (int)length(name);
        for (k = 0; k < m; ++k) {
            if (name[k] == ' ') {
                int d = k - (m - k - 1);
                if (d < 0) {
                    d = -d;
                }
                if (d < best) {
                    best = d;
                    cut = k;
                }
            }
        }
        if (cut < 0 || m * 13 - 1 <= 146) {
            for (k = 0; k < 15 && name[k]; ++k) {
                l1[k] = name[k];
            }
            l1[k] = 0;
            l2[0] = 0;
        } else {
            for (k = 0; k < cut && k < 15; ++k) {
                l1[k] = name[k];
            }
            l1[k] = 0;
            for (k = 0; k < 15 && name[cut + 1 + k]; ++k) {
                l2[k] = name[cut + 1 + k];
            }
            l2[k] = 0;
        }
        {
            int sc = 1;
            if ((int)length(l1) * 13 - 1 <= 146 && (!l2[0] || (int)length(l2) * 13 - 1 <= 146)) {
                sc = 2; /* both lines fit in the larger letters */
            }
#ifdef FROST_DSP_USAGE
            char dsp[16];
            frost_dsp_usage_text(&dsp_usage, dsp);
#else
            const char *dsp = "";
#endif
            int names = l2[0] ? 2 * (7 * sc + 1) + 4 : 7 * sc + 1; /* height of the name lines */
            h = names + (dsp[0] ? 6 + 7 : 0);
            top = 15 + (63 - h) / 2;
            text_heavy_center(top, l1, INK, sc);
            if (l2[0]) {
                text_heavy_center(top + 7 * sc + 5, l2, INK, sc);
            }
            if (dsp[0]) {
                int dn = (int)length(dsp);
                text_bold(80 - (dn * 7 - 1) / 2, top + h - 7, dsp, MUTED);
            }
        }
    } else { /* STOMP: read from a distance, so thick, big letters and no hint line */
        char pos[8] = "0/0";
        unsigned on = editor.desired_enabled[selected];
        unsigned empty = editor.types[selected] == FROST_EMPTY;
        const char *name = screen_name(editor.types[selected]);
        uint16_t ink = INK;
        if (empty) {
            ink = WIRE;
        } else if (on) {
            ink = effect_ink(editor.types[selected]);
        }
        pos[2] = (char)('0' + FROST_SLOT_COUNT);
        pos[0] = (char)('1' + editor_position(selected));
        /* 2026-12-05: no dark frame: on, the whole screen is the effect's colour and every letter
         * the same ink; off, dark with the colour as a frame at the screen's edge */
        if (!empty) {
            uint16_t color = effect_color(editor.types[selected]);
            if (on) {
                rect(0, 0, 160, 80, color);
            } else {
                round_box(0, 0, 160, 80, 5, BG, color);
            }
        }
        if (message) {
            rect(0, 0, 160, 12, BG);
            text_bold(5, 3, message, LIST_ALERT);
        } else {
            uint16_t hc = empty ? INK : ink;
            text_bold(5, 3, pos, hc);
            text_bold(155 - 5 * 7 + 1, 3, "STOMP", hc);
        }
        if (empty || globals.artwork_off) {
            stomp_name_mark(4, 12, 152, 66, name, ink, !empty && foot_mode() != 0u);
        } else {
            const FrostControlEffect *model = frost_control_find(editor.types[selected]);
            const char *label = model ? model->short_name : name;
            round_box(5, 14, 66, 64, 4, BG, ink);
            gear_draw(6, 14, 2, gear_slot_look(selected), on);
            {
                char shown[17];
                unsigned k = 0;
                int scale;
                int adv;
                while (label[k] && k < 15u) {
                    shown[k] = label[k];
                    ++k;
                }
                if (foot_mode() != 0u && k < 16u) {
                    shown[k++] = '*';
                }
                shown[k] = 0;
                scale = k * 13u <= 82u ? 2 : 1;
                adv = 6 * scale + 1;
                text_stretch(115 - ((int)k * adv - 1) / 2, 29, shown, ink, scale, scale);
            }
            {
                const char *status = on ? "ON" : "OFF";
                int n = (int)length(status);
                text_stretch(115 - (n * 13 - 1) / 2, 56, status, ink, 2, 2);
            }
        }
    }
}
/* The website's looper on the screen: the mode, the state in large letters, the loop's progress,
 * track and section. */
static unsigned loop_shown(void)
{
    return loop_state && (uint32_t)(gp5_ms() - loop_state_ms) < FROST_LOOP_KEEP_MS;
}
static void render_loop(void)
{
    static const char *const word[7] = {"", "READY", "REC", "DUB", "PLAY", "COUNT", "DRUMS"};
    uint16_t c = loop_state == 2   ? COLOR(255, 48, 60)
                 : loop_state == 3 ? COLOR(255, 150, 30)
                 : loop_state == 4 ? COLOR(50, 230, 110)
                 : loop_state == 5 ? COLOR(240, 240, 240)
                 : loop_state == 6 ? COLOR(180, 80, 255)
                                   : COLOR(70, 150, 255);
    char line[24];
    char *q = line;
    unsigned pos = loop_pos > 127u ? 127u : loop_pos;
    unsigned w = 144u * pos / 127u;
    rect(0, 0, 160, 80, BG);
    text_center(4, loop_state == 6 ? "DRUM MODE" : "LOOP MODE", INK, 1);
    unsigned state = loop_state < 7u ? loop_state : 0u;
    text_center(17, word[state], c, 3);
    rect(8, 47, 144, 8, COLOR(36, 40, 52));
    if (w) {
        rect(8, 47, (int)w, 8, c);
    }
    {
        const char *t = "TRACK ";
        while (*t) {
            *q++ = *t++;
        }
    }
    q = number(q, (loop_info & 3u) + 1u);
    {
        const char *t = "  SECTION ";
        while (*t) {
            *q++ = *t++;
        }
    }
    *q++ = (char)('A' + ((loop_info >> 2) % 3u));
    *q = 0;
    text_center(64, line, INK, 1);
}
static void render_popup(void)
{
    if (loop_shown()) {
        render_loop();
        return;
    }
    const char *title = popup_kind == 1   ? "CHAIN TOO BIG"
                        : popup_kind == 3 ? "MEMORY IN USE"
                        : popup_kind == 4 ? "ONLY ONE"
                        : popup_kind == 5 ? "OLD PRESET"
                        : popup_kind == 7 ? "LEGACY EQ"
                                          : "DSP LIMIT";
    const char *hint = popup_kind == 4   ? "ONE NAM AND ONE IR"
                       : popup_kind == 5 ? "PICK NAM AND IR"
                       : popup_kind == 6 ? "GLOBAL EQ IS OFF"
                       : popup_kind == 7 ? "FIXED BANDS ONLY"
                                         : "REMOVE AN EFFECT";
    char lost[12];
    if (popup_kind == 5 && old_left_out) {
        char *q = number(lost, old_left_out);
        const char *t = " LEFT OUT";
        while (*t) {
            *q++ = *t++;
        }
        *q = 0;
        title = lost;
        if (!old_was_fcm) {
            hint = "NOT IN THIS VERSION";
        }
    }
    char shares[24];
    /* "SHARES WITH SHIMMER": the block that holds the memory (short name, at most 9 letters) */
    if (popup_kind == 3) {
        const FrostControlEffect *d = frost_control_find(editor.clash);
        const char *t = "SHARES WITH ";
        const char *nm = d ? d->short_name : "";
        char *q = shares;
        unsigned k = 0;
        while (*t) {
            *q++ = *t++;
        }
        while (nm[k] && k < 9u) {
            *q++ = nm[k++];
        }
        *q = 0;
        hint = shares;
    }
    /* 2026-12-06: full screen like STOMP: yellow, the BPM big, the ms at the top right */
    if (tap_mode) {
        char big[12];
        char ms[12];
        char *q = big;
        const uint16_t y = COLOR(240, 212, 82);
        unsigned beat = tap_count ? tap_beat_now : tap_flash_beat(tap_slot);
        ms[0] = 0;
        if (beat) {
            unsigned bpm = (60000u + beat / 2u) / beat;
            q = number(q, bpm);
            *q++ = ' ';
            *q++ = 'B';
            *q++ = 'P';
            *q++ = 'M';
            *q = 0;
            q = number(ms, tap_count ? tap_period(beat) : beat);
            *q++ = ' ';
            *q++ = 'M';
            *q++ = 'S';
            *q = 0;
        } else {
            const char *t = "TAP";
            while (*t) {
                *q++ = *t++;
            }
            *q = 0;
            q = ms;
            t = "ON THE BEAT";
            while (*t) {
                *q++ = *t++;
            }
            *q = 0;
        }
        rect(0, 0, 160, 80, y);
        text_bold(5, 3, tap_target_now() ? "GLOBAL TAP" : "TAP TEMPO", BG);
        text_bold(156 - ((int)length(ms) * 7 - 1), 3, ms, BG);
        stomp_name(4, 12, 152, 66, big, BG);
        return;
    }
    if (!popup_kind) {
        return;
    }
    {
        /* a preset of regular Frost: a notice, not a refusal */
        const uint16_t red = popup_kind == 5 ? COLOR(240, 212, 82) : COLOR(255, 69, 69);
        rect(0, 0, 160, 80, red);
        text_bold(5, 3, hint, BG);
        stomp_name(4, 12, 152, 66, title, BG);
    }
}
/* A word in a block-menu control, centred on cx: bold when it fits `room` px, the small font
 * otherwise (cut to fit). */
static void menu_word(int cx, int y, const char *s, uint16_t c, int room)
{
    char cut[16];
    unsigned n = 0;
    while (s[n] && n < 15u) {
        cut[n] = s[n];
        ++n;
    }
    cut[n] = 0;
    if ((int)n * 7 - 1 <= room) {
        text_bold(cx - ((int)n * 7 - 1) / 2, y, cut, c);
        return;
    }
    while (n && (int)n * 6 - 1 > room) {
        cut[--n] = 0;
    }
    text(cx - ((int)n * 6 - 1) / 2, y, cut, c);
}
/* NAM and IR logos: one big block in the effect's colour (y 22..57, the block menu draws it 8 px
 * higher), the word in heavy letters in the middle; the model's or the IR's name goes at the
 * frame's bottom. */
static void icon_word(int cx, const char *w, int scale, uint16_t c)
{
    int n = (int)length(w);
    int tw = n * (6 * scale + 1) - 1;
    int th = 7 * scale + 1;
    round_fill(cx - 22, 22, 44, 36, 5, c);
    text_heavy(cx - tw / 2, 22 + (36 - th) / 2, w, BG, scale);
}
static void icon_nam(int cx, uint16_t c)
{
    icon_word(cx, "NAM", 2, c);
}
static void icon_ir(int cx, uint16_t c)
{
    icon_word(cx, "IR", 3, c);
}
/* LARGE chain in CTL mode (2026-12-05): only the blocks in the preset's CTL group are shown and
 * PARA steps between them; none assigned: every block. */
static unsigned chain_only(void)
{
    unsigned i;
    unsigned m = 0;
    if (globals.chain_size != FROST_CHAIN_LARGE || globals.footswitch_ctl != FOOT_CTL) {
        return 0;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if ((ctl_mask >> i) & 1u && editor.types[i] != FROST_EMPTY) {
            m |= 1u << i;
        }
    }
    return m;
}
/* The blocks the chain shows (2026-12-06, as the website): every effect, and of the empty slots
 * only the first in chain order (where the next effect goes), so a chain grows one slot at a time
 * up to nine; the selected block is always shown. PARA skips the others in CHAIN and STOMP. */
static unsigned chain_shown(void)
{
    unsigned i;
    unsigned m = 1u << selected;
    unsigned empty = 0;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        unsigned sl = editor.order[i];
        if (editor.types[sl] != FROST_EMPTY) {
            m |= 1u << sl;
        } else if (!empty) {
            m |= 1u << sl;
            empty = 1;
        }
    }
    return m;
}
/* Carousel uses only actual chain slots plus the normal first empty edit slot.
 * PARA only moves the cursor. A selected effect's status is confirmed DSP
 * state; WAIT means an enable/disable is in flight. */
static const char *board_slot_name(unsigned s)
{
    return s >= FROST_SLOT_COUNT || editor.types[s] == FROST_EMPTY ? "EMPTY"
                                                                   : screen_name(editor.types[s]);
}
static unsigned board_ctl_slot(unsigned pos)
{
    unsigned i;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        unsigned s = editor.order[i];
        if (editor.types[s] != FROST_EMPTY) {
            if (!pos) {
                return s;
            }
            --pos;
        }
    }
    return FROST_SLOT_COUNT;
}
static unsigned board_ctl_count(void)
{
    unsigned n = 0;
    unsigned i;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (editor.types[i] != FROST_EMPTY) {
            ++n;
        }
    }
    return n + 1u;
}
static unsigned board_ctl_targets(void)
{
    unsigned i;
    unsigned mask = 0;
    ctl_sync();
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (editor.types[i] != FROST_EMPTY) {
            mask |= ctl_mask & (1u << i);
        }
    }
    return mask;
}
/* Pedalboard mode uses the same CTL assignment for onboard and MIDI.
 * A mixed group engages all its members; a fully engaged group disengages. */
static void board_ctl_apply(unsigned odd)
{
    unsigned targets = board_ctl_targets();
    unsigned mask = 0;
    unsigned i;
    if (!targets || !editor_editable(&editor)) {
        return;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (editor.types[i] != FROST_EMPTY && editor.desired_enabled[i]) {
            mask |= 1u << i;
        }
    }
    /* An even but nonzero number of queued toggles leaves a uniform group as
     * it was. A mixed group would turn fully on, then fully off. Apply that
     * final mask without briefly engaging extra effects. */
    unsigned active = mask & targets;
    if (!odd && (!active || active == targets)) {
        return;
    }
    unsigned next = odd && active != targets ? mask | targets : mask & ~targets;
    if (editor_queue_mask(&editor, next)) {
        changed = 1;
        ++generation;
    }
}
static void render_board_ctl(const char *message)
{
    unsigned count = board_ctl_count();
    unsigned first;
    unsigned i;
    unsigned mask = board_ctl_targets();
    if (board_ctl_pos >= count) {
        board_ctl_pos = count - 1u;
    }
    first = board_ctl_pos >= 3u ? board_ctl_pos - 2u : 0u;
    list_title("CTL GROUP", message);
    for (i = first; i < count && i < first + 3u; ++i) {
        unsigned slot = board_ctl_slot(i);
        list_row(i - first,
                 slot < FROST_SLOT_COUNT ? board_slot_name(slot) : "BACK",
                 INK,
                 i == board_ctl_pos,
                 slot < FROST_SLOT_COUNT && ((mask >> slot) & 1u));
    }
}
static void render_board(void)
{
    unsigned items[FROST_SLOT_COUNT];
    unsigned n = 0;
    unsigned at = 0;
    unsigned active = 0;
    unsigned i;
    unsigned mask = chain_shown();
    unsigned state = bypass_status(gp5_ms());
    const uint16_t green = COLOR(95, 230, 120);
    const char *route = state == FROST_BYPASS_UNKNOWN   ? "BYPASS UNKNOWN"
                        : midi_bypass                   ? "MANUAL BYPASS"
                        : state == FROST_BYPASS_TRUE    ? "TRUE BYPASS"
                        : state == FROST_BYPASS_DIGITAL ? "DIGITAL BYPASS"
                        : state == FROST_BYPASS_CHECKING ||
                                (global_client.dsp_mode & FROST_GLOBAL_BYPASS) ||
                                global_client.ana_applied
                            ? "CHECKING"
                            : "DSP ACTIVE";
    uint16_t route_ink = state == FROST_BYPASS_TRUE      ? INK
                         : state == FROST_BYPASS_DIGITAL ? green
                                                         : FOCUS;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        unsigned s = editor.order[i];
        if (editor.types[s] != FROST_EMPTY && editor.enabled[s]) {
            ++active;
        }
        if ((mask >> s) & 1u) {
            if (s == selected) {
                at = n;
            }
            items[n++] = s;
        }
    }
    if (!n) {
        items[n++] = selected;
        at = 0;
    }
    unsigned empty = editor.types[selected] == FROST_EMPTY;
    unsigned on = !empty && editor.enabled[selected];
    unsigned pending = !empty && editor.desired_enabled[selected] != editor.enabled[selected];
    unsigned mixed = 0;
    unsigned targets = 0;
    if (board_group) {
        unsigned applied = 0;
        unsigned desired = 0;
        targets = board_ctl_targets();
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            if ((targets >> i) & 1u) {
                if (editor.enabled[i]) {
                    applied |= 1u << i;
                }
                if (editor.desired_enabled[i]) {
                    desired |= 1u << i;
                }
            }
        }
        empty = !targets;
        pending = applied != desired;
        on = targets && applied == targets;
        mixed = applied && !on;
    }
    uint16_t c = on ? green : WIRE;
    char pos[8];
    char count[8];
    char *q = number(pos, board_group ? 1u : at + 2u);
    *q++ = '/';
    q = number(q, n + 1u);
    *q = 0;
    q = number(count, active);
    *q++ = ' ';
    *q++ = 'O';
    *q++ = 'N';
    *q = 0;
    rect(0, 0, 160, 80, BG);
    text(4, 3, "BOARD", FOCUS);
    text(38, 3, pos, MUTED);
    text(156 - (int)length(route) * 6 + 1, 3, route, route_ink);
    {
        unsigned l = !board_group && at ? items[at - 1u] : FROST_SLOT_COUNT;
        unsigned r = FROST_SLOT_COUNT;
        if (board_group) {
            r = items[0];
        } else if (at + 1u < n) {
            r = items[at + 1u];
        }
        round_box(1, 22, 48, 35, 4, COLOR(16, 25, 41), WIRE);
        round_box(111, 22, 48, 35, 4, COLOR(16, 25, 41), WIRE);
        menu_word(globals.artwork_off ? 20 : 16,
                  34,
                  l < FROST_SLOT_COUNT ? board_slot_name(l)
                  : board_group        ? "LIST"
                                       : "CTL",
                  l < FROST_SLOT_COUNT && editor.enabled[l] ? green : MUTED,
                  globals.artwork_off ? 34 : 30);
        menu_word(globals.artwork_off ? 140 : 144,
                  34,
                  r < FROST_SLOT_COUNT ? board_slot_name(r) : "LIST",
                  r < FROST_SLOT_COUNT && editor.enabled[r] ? green : MUTED,
                  globals.artwork_off ? 34 : 30);
        if (l < FROST_SLOT_COUNT && editor.enabled[l]) {
            round_fill(5, 26, 4, 4, 1, green);
        }
        if (r < FROST_SLOT_COUNT && editor.enabled[r]) {
            round_fill(151, 26, 4, 4, 1, green);
        }
    }
    round_box(globals.artwork_off ? 40 : 32,
              14,
              globals.artwork_off ? 80 : 96,
              51,
              4,
              COLOR(11, 27, 32),
              pending ? FOCUS : c);
    if (!globals.artwork_off && !board_group && !empty) {
        const FrostControlEffect *model = frost_control_find(editor.types[selected]);
        const char *name = model ? model->short_name : board_slot_name(selected);
        const char *status = on ? "ON" : "OFF";
        if (pending) {
            status = "WAIT";
        }
        int n = (int)length(status);
        int scale = pending ? 1 : 2;
        int adv = 6 * scale + 1;
        text_heavy_center(17, name, INK, 1);
        gear_draw(37, 28, 1, gear_slot_look(selected), on);
        text_stretch(99 - (n * adv - 1) / 2, 41, status, pending ? FOCUS : c, scale, scale);
    } else {
        {
            const char *name = board_group ? "CTL GROUP" : board_slot_name(selected);
            unsigned len = length(name);
            if (len <= 5u) {
                text_heavy_center(22, name, INK, 2);
            } else if (len <= 10u) {
                text_heavy_center(25, name, INK, 1);
            } else {
                char a[11];
                char b[11];
                unsigned split = 0;
                unsigned k;
                unsigned best = 99;
                for (k = 1; k < len && k < 10u; ++k) {
                    if (name[k] == ' ' && len - k - 1u <= 10u) {
                        unsigned left = k;
                        unsigned right = len - k - 1u;
                        unsigned diff = left > right ? left - right : right - left;
                        if (diff < best) {
                            best = diff;
                            split = k;
                        }
                    }
                }
                unsigned skip = split ? 1u : 0u;
                if (!split) {
                    split = len / 2u > 10u ? 10u : len / 2u;
                }
                for (k = 0; k < split; ++k) {
                    a[k] = name[k];
                }
                a[k] = 0;
                for (k = 0; k < 10u && name[split + skip + k]; ++k) {
                    b[k] = name[split + skip + k];
                }
                b[k] = 0;
                text_heavy_center(20, a, INK, 1);
                text_heavy_center(30, b, INK, 1);
            }
        }
        const char *status;
        if (empty) {
            status = board_group ? "SET" : "ADD";
        } else if (pending) {
            status = "WAIT";
        } else if (mixed) {
            status = "MIXED";
        } else {
            status = on ? "ON" : "OFF";
        }
        text_heavy_center(46, status, pending || mixed ? FOCUS : c, 2);
    }
    text(4, 70, count, active ? green : MUTED);
    text(156 - 10 * 6 + 1, 70, "TURN / TAP", MUTED);
}
static Parameter editor_eq_parameter(const FrostControlEffect *e, unsigned ip)
{
    Parameter p = e->p[ip];
    const FrostGraphicView *g = eq_view_graphic(editor.types[selected]);
    if (g && !(g->bass && ip == g->instr)) {
        p.step = 1; /* on-device dB controls: one tenth per slow detent */
    }
    if (g && g->bass && ip - g->first < g->count) {
        p.name = eq_view_graphic_bands(g, selected)[ip - g->first].label;
    }
    const unsigned bands = frost_peq_count(editor.types[selected]);
    if (bands && ip % 3u == 1u) {
        const unsigned shelves = (unsigned)editor_integer(&editor, selected, 0u);
        if (frost_peq_band_is_shelf(shelves, (ip - 1u) / 3u, bands)) {
            static const char *const labels[] = {"LOW", "HIGH"};
            static const char *const names[] = {"B1 SHELF", "B2 SHELF", "B3 SHELF"};
            p = (Parameter){names[(ip - 1u) / 3u], "", 0, 1, 1, 0, 1, labels};
        } else {
            static const char *const names[] = {"B1 Q", "B2 Q", "B3 Q"};
            p = (Parameter){names[(ip - 1u) / 3u], "", 25, 1000, 5, 71, 100, 0};
        }
    }
    return p;
}
static void render(void)
{
    const FrostControlEffect *e = frost_control_find(editor.types[selected]);
    unsigned i;
    const char *message = editor_message();
    rect(0, 0, 160, 80, BG);
    /* A standing-height readable home card; menus, tuner and existing
     * emergency/refusal/looper popups retain their ordinary controls. */
    if (view == FROST_PEDALBOARD) {
        render_board();
        if (message) {
            rect(0, 69, 160, 11, BG);
            text_center(71, message, LIST_ALERT, 1);
        }
        return;
    }
    if (view == FROST_BOARD_CTL_LIST) {
        render_board_ctl(message);
        return;
    }
    if (is_home_view(view) && (!board_mode() || view == PRESET_HOME)) {
        unsigned bypass = bypass_status(gp5_ms());
        if (bypass != FROST_BYPASS_NONE) {
            uint16_t ink = bypass == FROST_BYPASS_DIGITAL ? COLOR(95, 230, 120) : INK;
            const char *title = bypass == FROST_BYPASS_TRUE      ? "TRUE BYPASS"
                                : bypass == FROST_BYPASS_DIGITAL ? "DIGITAL BYPASS"
                                : bypass == FROST_BYPASS_UNKNOWN ? "BYPASS UNKNOWN"
                                                                 : "CHECKING BYPASS";
            round_box(0, 0, 160, 80, 5, BG, ink);
            if (board_mode() && view == PRESET_HOME) {
                /* Full standing-height status on the preset card, not just a tiny footer.
                 * Keep the preset's name above the status to identify what returns on stomp. */
                char name[17];
                unsigned n;
                current_name(name);
                for (n = 0; name[n] && n < 16u; ++n) {
                    unsigned c = (unsigned char)name[n];
                    if (c >= 'a' && c <= 'z') {
                        c -= 32;
                    }
                    name[n] = (char)(c >= 32 && c <= 90 ? c : '*');
                }
                name[n] = 0;
                text_center(3, name, ink, 1);
                stomp_name(4, 14, 152, message ? 53 : 64, title, ink);
            } else {
                stomp_name(4, 3, 152, message ? 64 : 74, title, ink);
            }
            if (message) {
                rect(0, 69, 160, 11, BG);
                text_center(71, message, LIST_ALERT, 1);
            }
            return;
        }
    }
    if (view >= SETTINGS && view <= SETLIST_HOME) {
        render_stage2b(message);
        return;
    }
    if (view == CHAIN) {
        /* no title bar in any size (2026-12-05): the blocks fill the screen; the preset (or the
         * setlist) is the LIST screen, a PARA stop before block 1; an error shows in a strip at the
         * bottom */
        FrostChainShow v;
        uint8_t shown[FROST_SLOT_COUNT];
        unsigned n = 0;
        unsigned m = chain_shown();
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            if ((m >> editor.order[i]) & 1u) {
                shown[n++] = editor.order[i];
            }
        }
        v.types = editor.types;
        v.enabled = editor.desired_enabled;
        v.order = shown;
        v.count = n;
        v.selected = selected;
        v.head = 0;
        v.preset = 0;
        v.dsp = 0;
        v.only = chain_only();
        chain_view_draw(&v, globals.chain_size);
        if (message) {
            rect(0, 69, 160, 11, BG);
            {
                unsigned n = length(message);
                text(80 - (int)(n * 6u - 1u) / 2, 71, message, LIST_ALERT);
            }
        }
    } else if (view == TYPE_CATEGORY) {
        /* the categories three across like the LARGE home chain: the chosen one ringed in the
         * middle with its neighbours either side (the list wraps), each a block in its colour with
         * its short name; BACK at the end */
        static const char *const pick_tags[FROST_CATEGORIES] = {
            "OD", "DST", "DLY", "REV", "MOD", "DYN", "CAB", "AMP", "PIT", "EQ"};
        unsigned k;
        for (k = 0; k < 3u; ++k) {
            unsigned c = k == 1u ? pick_category : picker_near(pick_category, k ? 1 : -1);
            unsigned back = c == FROST_CATEGORIES;
            int x = big_xs[k];
            if (k == 1u) {
                big_ring(x, back ? FOCUS : category_focus(c));
            }
            if (back) {
                big_word(x, "BACK", BG, WIRE, INK);
            } else {
                big_word(x, pick_tags[c], category_color(c), category_color(c), category_ink(c));
            }
        }
        if (message) {
            rect(0, 0, 160, 11, BG);
            text(80 - (int)(length(message) * 6u - 1u) / 2, 2, message, LIST_ALERT);
        }
    } else if (view == TYPE_MODEL) {
        /* the category's effects as pedals, two across (2026-12-05: bigger names): pictogram and
         * name, the chosen one ringed; BACK at the end */
        unsigned count = picker_count(pick_category);
        unsigned total = count + 1u;
        unsigned first = two_first(pick_model, total);
        unsigned k;
        for (k = 0; k < 2u && first + k < total; ++k) {
            unsigned at = first + k;
            int x = two_xs[k];
            if (at == pick_model) {
                two_ring(x, at == count ? FOCUS : effect_focus(picker_type(pick_category, at)));
            }
            if (at == count) {
                two_word(x, "BACK", BG, WIRE, INK);
            } else {
                unsigned t = picker_type(pick_category, at);
                two_pedal(x, t, 1u);
                if (t == editor.types[selected]) {
                    round_fill(x + 67, 6, 5, 5, 2, effect_ink(t));
                }
            } /* the block's current effect: a dot in the corner */
        }
        if (message) {
            rect(0, 0, 160, 11, BG);
            text(80 - (int)(length(message) * 6u - 1u) / 2, 2, message, LIST_ALERT);
        }
    } else if (view == NAM_LIST || view == IR_LIST) {
        unsigned kind = list_kind();
        unsigned total = list_total();
        unsigned first = list_pos >= 3u ? list_pos - 2u : 0u;
        unsigned cur = kind ? ir_cabs[selected] : (unsigned)editor_integer(&editor, selected, 0);
        char label[24];
        list_title(kind == 2u ? "NAM CABS"
                   : kind     ? "CAB IR"
                              : "NAM MODELS",
                   message ? message : list_notice);
        for (i = first; i < total && i < first + 3u; ++i) {
            if (i + 1u == total) {
                list_row(i - first, "BACK", INK, i == list_pos, 0);
            } else {
                unsigned have = pick_row(kind, i, label);
                list_row(i - first, label, have ? INK : WIRE, i == list_pos, i == cur);
            }
        }
    } else if (view == PRESETS || view == PRESET_CONFIRM) {
        char label[24];
        if (view == PRESETS) {
            unsigned at = preset_row_pos(preset_choice);
            unsigned first = at >= 3 ? at - 2 : 0;
            list_title("PRESETS", message);
            for (i = first; i < PRESET_ROWS && i < first + 3; ++i) {
                unsigned c = preset_row_at(i);
                if (c < FROST_PRESETS) {
                    preset_label(c, label);
                }
                if (c == PRESET_ROW_SAVE) {
                    list_row(i - first,
                             "SAVE PRESET",
                             current_preset < FROST_PRESETS ? INK : WIRE,
                             c == preset_choice,
                             0);
                } else {
                    list_row(i - first,
                             c == FROST_PRESETS ? "BACK" : label,
                             c < FROST_PRESETS && !store_preset(c) ? WIRE : INK,
                             c == preset_choice,
                             c < FROST_PRESETS && c == current_preset);
                }
            }
        } else {
            /* the preset's name in the title, or (yellow) what the chosen answer does; the answers
             * as big rows */
            static const char *const answers[5] = {"CANCEL", "LOAD", "SAVE", "NAME", "COLOR"};
            unsigned stored = store_preset(preset_choice) != 0;
            unsigned first = preset_action >= 2u ? preset_action - 2u : 0u;
            const char *q;
            preset_label(preset_choice, label);
            if (message) {
                q = message;
            } else if (preset_action == 4u) {
                q = "CHANGE CARD COLOR?";
            } else if (preset_action == 3) {
                q = stored ? "RENAME THIS PRESET?" : "SAVE WITH A NAME?";
            } else if (preset_action == 2) {
                q = stored ? "OVERWRITE THIS PRESET?" : "SAVE THE SOUND HERE?";
            } else if (preset_action == 1) {
                q = stored ? "REPLACE ALL EDITS?" : "LOAD EMPTY CHAIN?";
            } else {
                q = label;
            }
            {
                uint16_t c = message || preset_action ? LIST_ALERT : INK;
                if ((int)length(q) * 7 <= 150) {
                    text_bold(5, 3, q, c);
                } else {
                    text(5, 3, q, c);
                }
                line(4, 12, 155, 12, WIRE);
            }
            for (i = 0; i < 3u; ++i) {
                /* NAME scrolls the list up one */
                list_row(i, answers[first + i], INK, preset_action == first + i, 0);
            }
        }
    } else if (view == FROST_PRESET_COLOR) {
        const FrostPresetColor *p = &preset_colors[preset_color_pick];
        char label[17];
        store_preset_name(preset_choice, label);
        round_fill(0, 0, 160, 80, 6, p->bg);
        text_center(3, p->name, p->ink, 1);
        card_name(4, 15, 152, 42, label, p->ink);
        text_center(
            68, preset_color_notice ? preset_color_notice : "PRESS PARA TO SAVE", p->ink, 1);
    } else if (view == PRESET_NAME) {
        /* top: the name so far (the automatic name dim while it is empty), a blue bar where the
         * next character goes, the count on the right; up to ten characters in the big font, then
         * the bold one. Below: the wheel, the character under the ring big, two each side smaller.
         */
        static const int wheel_x[5] = {10, 38, 80, 122, 150};
        char auto_name[17];
        char one[2] = {0, 0};
        const char *s = name_len ? name_text : auto_name;
        int big = name_len <= 10u;
        int adv = big ? 11 : 7;
        int j;
        unsigned k;
        store_auto_name(preset_choice, auto_name);
        if (name_notice) {
            text_bold(5, 6, name_notice, LIST_ALERT);
        } else {
            if (big) {
                text_tag(5, 4, s, name_len ? INK : WIRE);
            } else {
                text_bold(5, 8, s, INK);
            }
            for (k = 0; k < name_len; ++k) {
                if (name_text[k] == ' ') {
                    /* spaces show as a dim dot */
                    rect(5 + (int)k * adv + adv / 2 - 2, big ? 12 : 11, 2, 2, WIRE);
                }
            }
            if (name_len < FROST_PST_NAME) {
                rect(5 + (int)name_len * adv, big ? 20 : 17, adv - 2, 2, FOCUS);
            }
            {
                char count[6];
                count[0] = (char)('0' + name_len / 10u);
                count[1] = (char)('0' + name_len % 10u);
                count[2] = '/';
                count[3] = '1';
                count[4] = '6';
                count[5] = 0;
                text(127, 8, count, name_len >= FROST_PST_NAME ? LIST_ALERT : WIRE);
            } /* right edge on the rule's end, x 155 */
        }
        line(4, 24, 155, 24, WIRE);
        for (j = -2; j <= 2; ++j) {
            unsigned item =
                (unsigned)(((int)name_pick + j + 2 * (int)NAME_ITEMS) % (int)NAME_ITEMS);
            int cx = wheel_x[j + 2];
            const char *word;
            uint16_t c;
            if (item == NAME_AUTO) {
                word = "AUTO";
            } else if (item == NAME_OK) {
                word = "OK";
            } else {
                word = item == NAME_DEL ? "DEL" : 0;
            }
            if (item == NAME_OK) {
                c = FOCUS;
            } else {
                c = word ? LIST_ALERT : INK;
            }
            if (!j) { /* under the ring */
                int w = word ? (int)length(word) * 13 + 11 : 40;
                round_fill(cx - w / 2 - 2, 28, w + 4, 51, 6, FOCUS);
                round_fill(cx - w / 2, 30, w, 47, 4, BG);
                if (word) {
                    text_heavy(cx - ((int)length(word) * 13 - 1) / 2, 46, word, c, 2);
                } else if (name_chars[item] == ' ') {
                    rect(cx - 12, 64, 25, 3, INK);
                    rect(cx - 12, 55, 3, 10, INK);
                    rect(cx + 10, 55, 3, 10, INK);
                } else {
                    one[0] = name_chars[item];
                    text_heavy(cx - 10, 39, one, INK, 4);
                }
            } else if (j == -1 || j == 1) {
                if (word) {
                    text(cx - ((int)length(word) * 6 - 1) / 2, 50, word, c);
                } else if (name_chars[item] == ' ') {
                    rect(cx - 6, 60, 13, 2, INK);
                    rect(cx - 6, 55, 2, 6, INK);
                    rect(cx + 5, 55, 2, 6, INK);
                } else {
                    one[0] = name_chars[item];
                    text_heavy(cx - 6, 46, one, INK, 2);
                }
            } else if (!word) { /* the outer two: characters only, dim */
                if (name_chars[item] == ' ') {
                    rect(cx - 4, 58, 9, 1, WIRE);
                    rect(cx - 4, 55, 1, 4, WIRE);
                    rect(cx + 4, 55, 1, 4, WIRE);
                } else {
                    one[0] = name_chars[item];
                    text(cx - 2, 50, one, WIRE);
                }
            }
        }
    } else {
        /* The block menu, without a title bar: every control a tall frame (y 1..78), three at a
         * time, moving sideways like the knobs. First the effect itself (a block in its colour with
         * its tag and name, like the categories: a press picks another), then the parameters (knobs
         * and switches), CAB (a cabinet), POSITION, REMOVE, CTL, ON/OFF and BACK. Each control: its
         * name at the top, its picture, its value at the bottom. */
        /* 2026-12-05: the effect is two thirds of the first page (its name only, as big as it
         * fits), the first control beside it; then three controls a page. Slots: the effect takes 0
         * and 1, row r slot r+2. */
        unsigned eq_index = 0;
        if (view == VALUE && row_kind(e, parameter, &eq_index) == ROW_PARAM) {
            const Parameter desc = editor_eq_parameter(e, eq_index);
            if (eq_view_render(editor.types[selected], selected, eq_index, &desc, message)) {
                return;
            }
        }
        unsigned total = row_total(e) + 1u;
        unsigned shown_at = param_head && view == PARAMETERS ? 0u : parameter + 1u;
        unsigned page = (shown_at ? shown_at + 1u : 0u) / 3u;
        static const int at[3][3] = {{80, 0, 0}, {52, 108, 0}, {27, 80, 133}};
        unsigned first_v = page ? page * 3u - 1u : 0u;
        unsigned count;
        if (page) {
            count = total - first_v > 3u ? 3u : total - first_v;
        } else {
            count = total > 2u ? 2u : total;
        }
        unsigned j;
        uint16_t color =
            editor.types[selected] == FROST_EMPTY ? WIRE : effect_color(editor.types[selected]);
        for (j = 0; j < count; ++j) {
            unsigned vrow = first_v + j;
            unsigned row = vrow - 1u;
            unsigned ip = 0;
            unsigned rk;
            unsigned sel;
            unsigned turning;
            int cx = page ? at[count - 1u][j] : 133;
            char shown[24];
            const char *word = "";
            uint16_t wc;
            /* the effect: its block, outlined when off, a blue ring when selected */
            if (vrow == 0u) {
                unsigned t = editor.types[selected];
                unsigned empty = t == FROST_EMPTY;
                unsigned on = !empty && editor.desired_enabled[selected];
                uint16_t ink;
                if (on) {
                    ink = effect_ink(t);
                } else {
                    ink = empty ? MUTED : INK;
                }
                if (param_head && view == PARAMETERS) {
                    round_fill(1, 1, 104, 78, 6, effect_focus(t));
                    round_fill(3, 3, 100, 74, 4, BG);
                }
                round_box(5, 5, 96, 70, 4, on ? color : BG, color);
                if (empty) {
                    fit_word(53, 29, "+", ink, 88, 1);
                } else {
                    fit_name(53, 40, screen_name(t), ink, 88, 0, 0);
                }
                continue;
            }
            rk = row_kind(e, row, &ip);
            sel = !param_head && row == parameter;
            turning = sel && view == VALUE;
            wc = INK;
            if (turning) {
                wc = FOCUS;
            } else if (sel) {
                wc = color;
            }
            if (sel) {
                int v = view == VALUE;
                round_fill(cx - 25, 1, 50, 78, 5, color);
                round_fill(cx - 24 + v, 2 + v, 48 - 2 * v, 76 - 2 * v, 4, BG);
            }
            if (rk != ROW_PARAM) { /* the block's other controls */
                const char *top;
                if (rk == ROW_CAB) {
                    top = "CAB";
                } else if (rk == ROW_POSITION) {
                    top = "POSITION";
                } else if (rk == ROW_REMOVE) {
                    top = turning ? "SURE" : "REMOVE";
                } else if (rk == ROW_CTL) {
                    top = "CTL";
                } else {
                    top = rk == ROW_ACTIVE ? "POWER" : "BACK";
                }
                uint16_t tc = sel ? color : INK;
                if (rk == ROW_REMOVE && turning) {
                    tc = COLOR(255, 69, 69);
                }
                if (rk != ROW_CAB) {
                    menu_word(cx, 6, top, tc, 46); /* the IR logo fills its place */
                }
                if (rk == ROW_POSITION) {
                    uint16_t cols[FROST_SLOT_COUNT];
                    uint8_t lit[FROST_SLOT_COUNT];
                    unsigned k;
                    unsigned place;
                    for (k = 0; k < FROST_SLOT_COUNT; ++k) {
                        unsigned t = editor.types[editor.order[k]];
                        lit[k] = t != FROST_EMPTY;
                        cols[k] = lit[k] ? effect_color(t) : BG;
                    }
                    place = turning ? choice : editor_position(selected);
                    pos_dial(cx, 44, place, FROST_SLOT_COUNT, cols, lit);
                } else if (rk == ROW_REMOVE) {
                    /* asking: red, SURE over it */
                    draw_dy = -2;
                    icon_trash(cx, 48, turning ? COLOR(255, 69, 69) : color);
                    draw_dy = 0;
                } else if (rk == ROW_CTL) {
                    unsigned on = turning ? choice : (ctl_mask >> selected) & 1u;
                    switch_draw(cx, 2u, on, color, BG);
                    word = on ? "ON" : "OFF";
                } else if (rk == ROW_ACTIVE) {
                    /* a press switches the block */
                    unsigned on = editor.desired_enabled[selected];
                    switch_draw(cx, 2u, on, color, BG);
                    word = on ? "ON" : "OFF";
                } else if (rk == ROW_CAB) {
                    draw_dy = -8;
                    icon_ir(cx, color);
                    draw_dy = 0;
                    (void)pick_name(
                        editor.types[selected] == FROST_NAM ? 2u : 1u, ir_cabs[selected], shown);
                    word = shown;
                    wc = sel ? color : INK;
                } else {
                    /* a circle as big as the knobs, where they are */
                    draw_dy = -6;
                    icon_back(cx, 50, 22, INK);
                    draw_dy = 0;
                }
                if (word[0]) {
                    menu_word(cx, 66, word, wc, 46);
                }
                continue;
            }
            {
                const Parameter desc = editor_eq_parameter(e, ip);
                const Parameter *p = &desc;
                int v = editor_integer(&editor, selected, ip);
                const unsigned peq_count = frost_peq_count(editor.types[selected]);
                if (peq_count) {
                    v = frost_peq_control_value(
                        (unsigned)editor_integer(&editor, selected, 0u), ip, v, peq_count);
                }
                if (!(editor.types[selected] == FROST_NAM && ip == 0u)) {
                    /* the NAM logo fills the model's place */
                    menu_word(cx, 6, p->name, sel ? color : INK, 46);
                }
                if (p->labels) {
                    /* a switch (two words a slide toggle, more a rotary selector), the current word
                     * under it */
                    unsigned pos = (unsigned)(v - p->minimum);
                    unsigned np = (unsigned)(p->maximum - p->minimum) + 1u;
                    if (np > 2u) {
                        draw_dy = -6;
                    }
                    switch_draw(cx, np, pos, color, BG);
                    draw_dy = 0;
                } else if (editor.types[selected] == FROST_NAM && ip == 0u) {
                    /* the amp model: its word, not a knob */
                    draw_dy = -8;
                    icon_nam(cx, color);
                    draw_dy = 0;
                    (void)pick_name(0u, (unsigned)(v < 0 ? 0 : v), shown);
                    menu_word(cx, 66, shown, sel ? color : INK, 46);
                    continue;
                } else {
                    draw_dy = -6;
                    knob_draw(
                        cx,
                        50,
                        (unsigned)((long)(v - p->minimum) * 1000L /
                                   (long)(p->maximum > p->minimum ? p->maximum - p->minimum : 1)),
                        color,
                        BG,
                        22);
                    draw_dy = 0;
                }
                if (frost_type_category(editor.types[selected]) == FROST_CATEGORY_EQ) {
                    eq_formatted(shown, p, v);
                    const int n = (int)length(shown);
                    const int advance = n * 6 - 1 <= 46 ? 6 : 5;
                    text_advance(cx - ((n - 1) * advance + 5) / 2, 66, shown, wc, advance);
                } else {
                    formatted(shown, p, v);
                    const unsigned cap = ip == frost_ring_tail_time_p(editor.types[selected])
                                             ? tail_cap_ms(selected)
                                             : 0u;
                    if (cap && v > (int)cap) {
                        char *q = number(shown, cap);
                        *q++ = 'M';
                        *q++ = 'A';
                        *q++ = 'X';
                        *q = 0;
                    }
                    menu_word(cx, 66, shown, wc, 46);
                }
            }
        }
        if (message) {
            /* an error: over the tops of the frames */
            rect(0, 0, 160, 12, BG);
            text(5, 3, message, LIST_ALERT);
        }
    }
}
void fw_init(void)
{
    midi_boot();
#ifdef FROST_FACTORY_PRESETS
    factory_store_init();
#endif
#ifdef FROST_LINE_TEST
    frost_line_control_init(&line_control);
#endif
    globals_load();
    board_auto_bypass = 0;
    board_tuner_inhibit = 0;
    board_ctl_pos = 0;
    board_group = 0;
    bypass_ui_key = 0;
    bypass_ui_since = gp5_ms();
    globals_apply_direct_monitor();
    globals_apply_bluetooth();
    setlist_init();
    global_client_init(&global_client, gp5_ms());
    globals_apply_backlight();
    settings_pos = 0;
    settings_menu = 0;
    boot_load_done = 0;
    last_preset_dirty = 0;
    para_long = 0;
    para_down = 0;
    settings_confirm = 0;
    settings_dirty = 0;
    settings_row = 0;
    current_preset = globals.last_preset;
    ab_preset = globals.ab_preset;
    ctl_pending = 0;
    recall_ctl_mask = 0;
    ctl_mask = 0;
    {
        unsigned i;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ctl_types[i] = FROST_EMPTY;
        }
    }
#if FROST_SLOT_COUNT > 6u
    save_writing = 255;
    save_held = 255;
    store_job.step = 0;
    store_job_failed = 0;
    files_writing = 0;
    files_busy = FROST_FILES_SECTORS;
#endif
#if FROST_SLOT_COUNT == 9u
    store_upgrade_init();
#endif
    last_input_ms = gp5_ms();
    para_down_ms = last_input_ms;
    editor_transport_status = 0;
    recall_pending = 0;
    tuner_client_init(&tuner_client, gp5_ms());
    tuner_ref_unlocked = 0;
    tuner_ref_dirty = 0;
    foot_pending = 0;
    foot_long = 0;
    foot_down = 0;
    foot_down_ms = gp5_ms();
    tuner_home = CHAIN;
    editor_init(&editor, gp5_ms());
    selected = 1;
    view = start_view();
    changed = 0;
    choice = 0;
    parameter = 0;
    foot_held = 0;
    pick_model = 0;
    pick_category = 0;
    preset_client_init(&preset_client);
    preset_action = 0;
    preset_choice = 0;
    ram_bank_init();
    capture_client_init(&capture_client);
    {
        unsigned i;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ir_cabs[i] = 0;
        }
    }
    ir_file_client_init(&editor);
    generation = 1;
    draw_generation = 0;
    band = 80;
    band_full = 1u;
    band_view = 0xFFu;
    last_para = gp5_ms() - 50u;
    foot_state = 0;
    foot_raw = 0;
    foot_raw_ms = gp5_ms() - 50u;
    foot_edge_ms = foot_raw_ms;
    popup_kind = 0;
    popup_seen = editor.refusals;
    popup_until = 0;
    tap_pending = 0;
    tap_count = 0;
    tap_mode = 0;
    tap_mark = 0;
    {
        unsigned k;
        for (k = 0; k < FROST_SLOT_COUNT; ++k) {
            tap_beat[k] = 0;
            tap_value[k] = 0;
            tap_phase[k] = 0;
        }
    }
#ifdef FROST_IR_LINK
    if (!irl.started) {
        nam_start();
        irl_start();
    }
#endif
#ifdef FROST_DSP_USAGE
    frost_dsp_usage_init(&dsp_usage, gp5_ms());
    dsp_usage_dirty = 0;
    dsp_usage_band = 16;
#endif
#ifdef FROST_BOOT_SPLASH
    boot_waiting = 0;
    boot_complete = 0;
    boot_band = 0;
    boot_mark = 0;
#endif
}
void fw_dsp_ready(void)
{
    midi_init();
#ifdef FROST_DSP_USAGE
    frost_dsp_usage_init(&dsp_usage, gp5_ms());
    dsp_usage_dirty = 0;
    dsp_usage_band = 16;
#endif
#ifdef FROST_LINE_TEST
    frost_line_control_init(&line_control);
#endif
    preset_client_init(&preset_client);
    capture_client_init(&capture_client);
    ir_file_client_init(&editor);
    global_client_init(&global_client, gp5_ms());
    tuner_client_init(&tuner_client, gp5_ms());
    foot_down = 0;
    editor_reconnect(&editor, gp5_ms());
    view = start_view();
    parameter = 0;
    boot_load_done = 0;
    ++generation;
}
/* One coherent editor-state unit drives the platform startup indicator. */
unsigned fw_setting_count(void)
{
    return 1;
}
unsigned fw_level(void)
{
#ifdef FROST_LINE_TEST
    return globals_level(line_control.level) * midi_volume / 127u;
#else
    return 0;
#endif
}
/* 32t: off = dim red, on = mint; a tempo block flashes yellow on the beat
 * (TEMPO LIGHT), on a Frost-blue base while TAP mode is open. */
#define FROST_LED_YELLOW GP5_LED(32, 26, 0)
#define FROST_LED_BLUE GP5_LED(5, 20, 32)
/* The light of an effect that is on / off, in the colours chosen in FOOTSWITCH -> LED ON / LED OFF.
 * While one of those two values is being changed, the footswitch shows it, whatever the effect is
 * doing. */
static unsigned led_colour(unsigned on)
{
    unsigned long rgb;
    unsigned k;
    if (view == SETTINGS_VALUE && settings_row == SET_LED_ON) {
        on = 1;
    } else if (view == SETTINGS_VALUE && settings_row == SET_LED_OFF) {
        on = 0;
    }
    if (on && globals.led_on != FROST_LED_ON_EFFECT) {
        return (unsigned)led_on_rgb[globals.led_on];
    }
    if (!on && globals.led_off != FROST_LED_OFF_DIM_EFFECT) {
        return (unsigned)led_off_rgb[globals.led_off];
    }
    rgb = frost_screen_rgb[frost_type_category(editor.types[selected])];
    k = on ? 32u : 4u; /* the colour of the selected block on the screen */
    return (unsigned)GP5_LED(
        ((rgb >> 16) & 255u) * k / 255u, ((rgb >> 8) & 255u) * k / 255u, (rgb & 255u) * k / 255u);
}
static unsigned loop_light(uint32_t now)
{
    static const uint32_t rgb[7] = {0u,
                                    GP5_LED(0, 10, 32),
                                    GP5_LED(32, 0, 0),
                                    GP5_LED(32, 14, 0),
                                    GP5_LED(0, 32, 0),
                                    GP5_LED(24, 24, 24),
                                    GP5_LED(18, 0, 32)};
    if (loop_state == 5u && (now / 250u) & 1u) {
        return GP5_LED(0, 0, 0);
    }
    return (unsigned)rgb[loop_state];
}
unsigned fw_active(void)
{
    unsigned on = editor.desired_enabled[selected];
    unsigned slot = tap_mode ? tap_slot : selected;
    unsigned beat;
    uint32_t now;
    {
        unsigned bypass = bypass_status(gp5_ms());
        if (bypass == FROST_BYPASS_TRUE) {
            return GP5_LED(2, 2, 2);
        }
        if (bypass == FROST_BYPASS_DIGITAL) {
            return GP5_LED(0, 2, 0);
        }
        if (bypass == FROST_BYPASS_CHECKING || bypass == FROST_BYPASS_UNKNOWN) {
            return GP5_LED(0, 0, 0);
        }
    }
    if (loop_state) {
        now = gp5_ms();
        if ((uint32_t)(now - loop_state_ms) < FROST_LOOP_KEEP_MS) {
            return loop_light(now);
        }
        loop_state = 0;
    }
    /* A/B: LED ON on the lower preset of the pair (A), LED OFF on B or with no pair yet */
    if (globals.footswitch_ctl == FOOT_AB && view == CHAIN && !tap_mode) {
        return led_colour(ab_preset < FROST_PRESETS && current_preset < ab_preset);
    }
    if (editor.types[selected] == FROST_EMPTY && !tap_mode && view != SETTINGS_VALUE &&
        !(globals.footswitch_ctl == FOOT_CTL && view == CHAIN)) {
        return GP5_LED(0, 0, 0); /* an empty block: no light */
    }
    if (foot_mode() >= 3u) {
        on = on &&
             foot_parameter(selected, editor.types[selected], hold_index(editor.types[selected])) ==
                 1; /* HOLD LATCH/MOMENT: lit while held */
    }
    if (globals.footswitch_ctl == FOOT_CTL && view == CHAIN) {
        unsigned i;
        /* STOMP always switches the selected block */
        on = 0;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            if ((ctl_mask & (1u << i)) && editor.types[i] != FROST_EMPTY &&
                editor.desired_enabled[i]) {
                on = 1;
            }
        }
        return led_colour(on);
    }
    if (!tap_tempo_on()) {
        return led_colour(on); /* 32u: TAP TEMPO OFF = the usual light */
    }
    if (!globals.tempo_light || !(tap_mode || (on && (view == CHAIN || view == STOMP)))) {
        return tap_mode ? FROST_LED_BLUE : led_colour(on);
    }
    beat = tap_mode && !tap_count ? 0u : tap_flash_beat(slot);
    if (!beat) {
        return tap_mode ? FROST_LED_BLUE : led_colour(on);
    }
    now = gp5_ms();
    if ((uint32_t)(now - tap_phase[slot]) % beat < FROST_TAP_FLASH_MS) {
        return FROST_LED_YELLOW;
    }
    return tap_mode ? FROST_LED_BLUE : led_colour(on);
}
int fw_take(uint32_t *id, uint32_t *value)
{
    (void)id;
    (void)value;
    return 0;
}
void fw_retry(uint32_t id)
{
    (void)id;
}
void fw_knob(unsigned knob)
{
#ifdef FROST_LINE_TEST
    frost_line_control_knob(&line_control, knob);
#else
    (void)knob;
#endif
}
unsigned fw_editor_ready(void)
{
    return !ir_file_client.state && !ir_file_client.recover &&
           !global_client_wanted(&global_client) && !capture_client.state && !preset_client.state &&
           editor.ready && !editor_pending(&editor);
}
unsigned fw_editor_interval(void)
{
    return preset_client.state || capture_client.state || ir_file_client.state ? 0u : 20u;
}
void fw_editor_transport_status(unsigned status)
{
    editor_transport_status = status;
}
/* An empty place passed on the way is no side of the pair. */
static void ab_note(unsigned before)
{
    if (before < FROST_PRESETS && before != current_preset && store_preset(before)) {
        ab_preset = before;
    }
}
static void fw_recall_finish(void)
{
    unsigned i;
    if (!recall_pending) {
        ctl_sync();
        return;
    }
    if (preset_client.state) {
        return;
    }
    if (preset_client.error) {
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ir_cabs[i] = recall_old_cabs[i];
            ir_file_client.held_cab[i] = 64;
        }
        current_preset = recall_previous;
        ir_file_client.next_check = 0;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ir_file_client.types[i] = editor.types[i]; /* keep the restored cabs */
        }
    } else {
        if (old_left_out || old_was_fcm) {
            popup_kind = 5;
            popup_until = gp5_ms() + FROST_POPUP_MS;
            ++generation;
        }
        changed = 0;
        ab_note(recall_previous);
        ctl_mask = recall_ctl_mask;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ctl_types[i] = editor.types[i];
        }
    }
    recall_pending = 0;
    ctl_sync();
}
/* Volatile RAM bank save (pre-stage-2 path; kept for the IR SOURCE picker's
 * RAM sources and bank export; the PRESETS menu now saves to flash). */
__attribute__((unused)) static int fw_ram_save(unsigned profile)
{
    if (ram_bank.epoch == UINT32_MAX || preset_client.state ||
        !capture_client_start(&capture_client, &editor, profile)) {
        return 0;
    }
    preset_client.error = 0;
    return 1;
}
/* Stored presets (preset_store.h): SAVE captures the compact body and writes
 * it to flash; LOAD uploads a stored record through the atomic recall. */
static int capture_client_store(unsigned preset, const uint32_t *words)
{
    unsigned i;
    unsigned nam = 0;
    unsigned ir = 0;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (words[FROST_PW_TYPES + i] == FROST_NAM) {
            nam = ir_cabs[i];
        }
        if (words[FROST_PW_TYPES + i] == FROST_IR) {
            ir = ir_cabs[i];
        }
    }
    store_write_cabs(words, nam, ir, store_ir_refs);
    ctl_sync();
    store_ctl_mask = ctl_mask;
    save_held = preset; /* save_service writes it */
    {
        unsigned before = current_preset;
        current_preset = preset;
        ab_note(before);
    }
    if (globals.last_preset != preset) {
        globals.last_preset = preset;
        globals.ab_preset = ab_preset;
        last_preset_dirty = globals_save(gp5_ms()) ? 0u : 1u;
    } else {
        last_preset_dirty = 0; /* Explicit SAVE only; no duplicate global write. */
    }
    return 1;
}
/* Next/previous place from `from` (255 = none yet), empty ones too (user, 2026-12-23), around the
 * end. */
static unsigned preset_beside(unsigned from, int dir)
{
    if (from >= FROST_PRESETS) {
        return dir > 0 ? 0u : FROST_PRESETS - 1u;
    }
    return (unsigned)(((int)from + dir + (int)FROST_PRESETS) % (int)FROST_PRESETS);
}
/* The same over stored presets only (A/B); 255 if none stored. */
static unsigned preset_step(unsigned from, int dir)
{
    unsigned k;
    unsigned i = from;
    for (k = 0; k < FROST_PRESETS; ++k) {
        i = preset_beside(i, dir);
        if (store_preset(i)) {
            return i;
        }
    }
    return 255;
}
static int fw_flash_save(unsigned preset)
{
    if (save_running()) {
        return 0;
    }
    if (preset >= FROST_PRESETS || ir_file_client.state || preset_client.state ||
        !capture_client_start_compact(&capture_client, &editor, preset)) {
        return 0;
    }
    preset_client.error = 0;
    return 1;
}
/* Main loop, every pass: the background writer and whoever waits for it. */
static void save_service(uint32_t now)
{
    store_job_tick();
    if (store_job_failed == FROST_PST_FIRM) {
        store_job_failed = 0;
        save_writing = 255;
        capture_client.error = 1;
        capture_client.reason = CAPTURE_REASON_STORE;
        ++generation;
    }
    if (save_writing != 255u && (!store_job.step || store_job.step == STORE_FORGET)) {
        save_writing = 255;
        ++generation;
    } /* the new copy counts */
    if (save_held != 255u && !store_job.step &&
        !(files_host_written && (uint32_t)(now - files_host_write_ms) < FROST_STORE_GUARD_MS)) {
        unsigned preset = save_held;
        save_held = 255;
        if (store_save_preset(preset, capture_client.words, now)) {
            save_writing = preset;
        } else {
            capture_client.error = 1;
            capture_client.reason = CAPTURE_REASON_STORE;
            store_save_label[0] = 0;
        }
        ++generation;
    }
    if (save_held == 255u) {
        globals_service(now);
    }
#ifdef FROST_BT_OWN
    bt_classic_service(now);
    if (save_held == 255u && !globals_due) {
        bt_keys_service(now);
    }
#endif
}
static uint32_t load_words[FROST_PRESET_COMPACT_WORDS];
/* An empty preset slot loads as a stored all-empty preset: every block EMPTY,
 * identity order, pre count 0, no CTL group. */
static void empty_record(uint8_t *rec)
{
    unsigned i;
    for (i = 0; i < FROST_PST_BYTES; ++i) {
        rec[i] = 0;
    }
    rec[2] = FROST_PST_VERSION;
    rec[3] = FROST_PST_VERSION >= 2u ? FROST_SLOT_COUNT : 0;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        rec[21 + i] = (uint8_t)i;
        rec[32 + store_rec_stride(rec) * i] = FROST_EMPTY;
    }
}
static int fw_flash_load(unsigned preset)
{
    uint8_t rec[FROST_PST_BYTES];
    uint32_t r = store_preset(preset);
    unsigned k;
    unsigned retain_ir = 0;
    unsigned reuse_ir = 0;
    unsigned custom_ir = 0;
    fw_recall_finish();
    if (preset >= FROST_PRESETS || ir_file_client.state || capture_client.state ||
        preset_client.state) {
        return 0;
    }
    if (preset == save_held || preset == save_writing) {
        return 0; /* its new sound is not in the flash yet */
    }
    if (!r) {
        empty_record(rec);
    } else {
        for (k = 0; k < FROST_PST_BYTES; ++k) {
            rec[k] = FROST_FILE_AT(r)[k];
        }
    }
    if (!store_record_to_words(rec, load_words)) {
        return 0;
    }
    for (k = 0; k < FROST_SLOT_COUNT; ++k) {
        if (load_words[FROST_PW_TYPES + k] == FROST_IR) {
            unsigned ref = store_ir_cab - 1u;
            if (store_ir_cab) {
                uint32_t crc = 0;
                uint32_t r = store_ir_record(ref, &crc);
                custom_ir |= 1u << k;
                /* Keep the previous cabinet during the route fade, as compact
                 * legacy recall does. Changed cabinets still upload afterward. */
                if (editor.types[k] == FROST_IR) {
                    retain_ir |= 1u << k;
                }
                if (r && !ir_file_client.recover && !ir_file_client.error[k] &&
                    editor.types[k] == FROST_IR && ir_file_client.types[k] == FROST_IR &&
                    ir_cabs[k] == ref + 1u && ir_file_client.held_cab[k] == ref + 1u &&
                    ir_file_client.held_crc[k] == crc) {
                    reuse_ir |= 1u << k;
                }
            }
        }
    }
    old_left_out = store_left_out;
    old_was_fcm = store_was_fcm;
    if (!preset_client_start_quick_assets(
            &preset_client, &editor, load_words, editor.revision, retain_ir)) {
        return 0;
    }
    recall_ctl_mask = store_rec_ctl(rec) & ((1u << FROST_SLOT_COUNT) - 1u);
    if (store_ir_made < FROST_SLOT_COUNT && (recall_ctl_mask >> store_nam_slot) & 1u) {
        recall_ctl_mask |= 1u << store_ir_made; /* one switch had both */
    }
    recall_pending = 1;
    recall_previous = current_preset;
    for (k = 0; k < FROST_SLOT_COUNT; ++k) {
        recall_old_cabs[k] = ir_cabs[k];
    }
    for (k = 0; k < FROST_SLOT_COUNT; ++k) {
        ir_cabs[k] = (uint16_t)(load_words[FROST_PW_TYPES + k] == FROST_IR    ? store_ir_cab
                                : load_words[FROST_PW_TYPES + k] == FROST_NAM ? store_nam_cab
                                                                              : 0u);
        ir_file_client.types[k] = load_words[FROST_PW_TYPES + k];
        if (!(preset_client.quick && (reuse_ir & (1u << k)))) {
            ir_file_client.held_cab[k] = preset_client.quick && !(custom_ir & (1u << k)) ? 0u : 64u;
            ir_file_client.held_crc[k] = 0;
        }
    }
    ir_file_client.next_check = 0;
    capture_client.error = 0;
    if (current_preset != preset) {
        current_preset = preset;
        last_preset_dirty = 1;
    }
    return 1;
}
/* Power-cycle memory (beta.11): the preset you land on is the boot preset.
 * A settings write erases controller flash and pauses the IR link, so the
 * cabinet IR drops out while it runs. The write waits until the preset has
 * been kept FROST_LAST_PRESET_HOLD_MS (an empty place is not remembered), the editor is idle and,
 * while an IR stream is running, its input has stayed under -40 dBFS for
 * FROST_LAST_PRESET_QUIET_MS. Browsing several presets costs one write. */
#define FROST_LAST_PRESET_HOLD_MS 2000u
#define FROST_LAST_PRESET_QUIET_MS 1500u
#define FROST_LAST_PRESET_RETRY_MS 5000u
#define FROST_LAST_PRESET_QUIET_Q23 83886 /* -40 dBFS of the Q23 IR input */
static uint32_t last_preset_since;
static uint32_t last_preset_quiet;
static uint32_t last_preset_next;
static unsigned last_preset_seen = 255u;
#ifdef FROST_IR_LINK
/* Main loop only. The IRQ owns irl_in: a torn read misjudges one look. */
static unsigned last_preset_loud(void)
{
    return irl.started && irl.loud;
}
#else
static unsigned last_preset_loud(void)
{
    return 0;
}
#endif
static void last_preset_service(uint32_t now)
{
    unsigned old;
    unsigned old_ab;
    if (last_preset_loud()) {
        last_preset_quiet = now;
    }
    if (current_preset != last_preset_seen) {
        last_preset_seen = current_preset;
        last_preset_since = now;
    }
    if (!last_preset_dirty || !boot_load_done || recall_pending || !fw_editor_ready()) {
        return;
    }
    if (current_preset >= FROST_PRESETS || !store_preset(current_preset) ||
        (current_preset == globals.last_preset && ab_preset == globals.ab_preset)) {
        last_preset_dirty = 0;
        return;
    }
    if ((uint32_t)(now - last_preset_since) < FROST_LAST_PRESET_HOLD_MS ||
        (uint32_t)(now - last_preset_quiet) < FROST_LAST_PRESET_QUIET_MS ||
        (int32_t)(now - last_preset_next) < 0) {
        return;
    }
    old = globals.last_preset;
    old_ab = globals.ab_preset;
    globals.last_preset = current_preset;
    globals.ab_preset = ab_preset; /* the A/B pair rides along */
    if (globals_save(now)) {
        last_preset_dirty = 0;
    } else {
        globals.last_preset = old;
        globals.ab_preset = old_ab;
        last_preset_next = now + FROST_LAST_PRESET_RETRY_MS;
    }
}
/* Expression pedal -> WAH position or input volume (firmware/protocol/expression_wire.h):
 * the latest CC 11 value is sent on its own light command, at most one in flight, the
 * newest value replacing older ones (no queue). 255 = nothing pending. The input volume
 * the DSP should have (midi_input_volume) is resent until the DSP has applied it, so a
 * WAH switching on or off moves the volume even while the pedal rests. */
#ifndef FROST_EXPRESSION_MIN_MS
#define FROST_EXPRESSION_MIN_MS 8u
#endif
/* A switched-off WAH's position waits until the pedal has rested this long (or the WAH
 * is switched on), so it does not halve the rate of the volume updates during a swell. */
#define FROST_EXPRESSION_REST_MS 60u
static unsigned expr_want = 255u;
static unsigned expr_awaiting;
static unsigned vol_sent = 127u;
static unsigned vol_sending;
static uint32_t expr_next_ms;
/* Both hardware and MIDI use exactly one volatile global bypass request. */
static void global_bypass_request(unsigned on, uint32_t now)
{
    midi_bypass = !!on;
    global_client.next_check = now;
    (void)bypass_ui_intent(now);
    ++generation;
}
/* A confirmed active block may release auto bypass even while parameter writes
 * are coalescing. Do not cross an uncertain route or enable transaction. */
static int board_release_ready(void)
{
    unsigned active = 0;
    unsigned i;
    if (!board_auto_bypass || editor.route_state || editor.mask_pending || editor.recover ||
        editor.retry_ready) {
        return 0;
    }
    if (editor.saved_len &&
        (editor.saved_len != FROST_SLOT_REQUEST_BYTES ||
         ((unsigned)editor.saved[0] | ((unsigned)editor.saved[1] << 8)) != FROST_SLOT_COMMAND ||
         frost_wire_get32(editor.saved + 12) != FROST_SLOT_PARAMETER)) {
        return 0;
    }
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        if (editor.dirty[i] & EDITOR_DIRTY_ENABLE) {
            return 0;
        }
        if (editor.types[i] != FROST_EMPTY && editor.enabled[i]) {
            active = 1;
        }
    }
    return active != 0;
}
/* Auto bypass tracks acknowledged chain state, never the browsing cursor.
 * Hold the previous route through in-flight changes. Before entering analog
 * we require the preference acknowledgement; after tuner, require a confirmed
 * bypass release so the unchanged DSP's safety lockout can clear. */
static void board_auto_service(uint32_t now)
{
    unsigned want = board_auto_bypass;
    unsigned i;
    if (!board_mode()) {
        want = 0;
    } else if (view == TUNER || tuner_client.dsp_active) {
        board_tuner_inhibit = 1;
        want = 0;
    } else if (board_tuner_inhibit) {
        want = 0;
        if (global_client.known && !(global_client.dsp_mode & FROST_GLOBAL_BYPASS) &&
            !midi_bypass) {
            board_tuner_inhibit = 0;
        }
    } else if (!boot_load_done || !editor_editable(&editor) ||
               (editor_pending(&editor) && !board_release_ready()) || preset_client.state ||
               capture_client.state || ir_file_client.state || ir_file_client.recover ||
               recall_pending || set_pending) {
        return;
    } else if (!global_client.ana_failed &&
               (!global_client.ana_known || global_client.ana_pref != globals.analog_bypass)) {
        want = 0;
    } else {
        want = 1;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            if (editor.types[i] != FROST_EMPTY && editor.enabled[i]) {
                want = 0;
                break;
            }
        }
    }
    if (want != board_auto_bypass) {
        board_auto_bypass = want;
        global_client.next_check = now;
        (void)bypass_ui_intent(now);
        ++generation;
    }
}
#include "midi_control.h"
/* Setlist selection only commits after the preset/asset clients settle. */
static int setlist_start(unsigned order, unsigned part)
{
    uint32_t p;
    setlist_refresh();
    p = setlist_part(order, part);
    if (!p || !fw_editor_ready() || !editor_editable(&editor) || set_pending) {
        return 0;
    }
    if (!store_preset(FROST_FILE_AT(p)[16])) {
        set_error = 1;
        ++generation;
        return 0;
    }
    if (!fw_flash_load(FROST_FILE_AT(p)[16])) {
        return 0;
    }
    set_prev_order = set_order;
    set_prev_part = set_part;
    set_order = order;
    set_part = part;
    set_pending = 1;
    set_error = 0;
    ++generation;
    return 1;
}
/* This part is the one playing: loading it again would only cut the sound (a song of one part). */
static int setlist_playing(unsigned order, unsigned part)
{
    uint32_t p = setlist_part(order, part);
    return p && set_loaded && !set_pending && order == set_order && part == set_part &&
           current_preset == FROST_FILE_AT(p)[16];
}
static void setlist_step(int dir, int song_only)
{
    unsigned o;
    unsigned p;
    setlist_refresh();
    o = set_order;
    p = set_part;
    if (!set_count || set_pending) {
        return;
    }
    if (set_loaded && !setlist_beside(&o, &p, dir, song_only, globals.set_loop == LOOP_SETLIST)) {
        return;
    }
    if (setlist_playing(o, p)) {
        set_error = 0;
        ++generation;
    } else {
        (void)setlist_start(o, p);
    }
}
/* PARA on the song card: pick a song, the sound stays; back on the playing song, nothing is picked.
 */
static void setlist_pick(int detents)
{
    int n = (int)set_count;
    int at = (int)(set_picking ? set_pick : set_order);
    if (!n) {
        return;
    }
    if (set_loaded) {
        set_error = 0; /* a part that was missing: the one before it still plays */
    }
    set_pick = (unsigned)((at + detents % n + n) % n);
    set_pick_error = 0;
    set_picking = set_pick != set_order;
}
/* A tap or a PARA press starts the picked song; it stays picked while the pedal cannot load yet or
 * its preset is missing. 0 = nothing was picked. */
static int setlist_start_pick(void)
{
    uint32_t p;
    setlist_refresh();
    if (!set_picking) {
        return 0;
    }
    p = setlist_part(set_pick, 0);
    if (p && !store_preset(FROST_FILE_AT(p)[16])) {
        set_pick_error = 1;
        ++generation;
        return 1;
    }
    if (setlist_start(set_pick, 0)) {
        setlist_unpick();
    }
    return 1;
}
/* "NN NAME" or "NN ----" (uppercase; characters the font lacks become '*'). */
static void preset_label(unsigned i, char out[24])
{
    char name[17];
    unsigned k;
    unsigned n = 0;
    out[n++] = (char)('0' + (i + 1) / 10);
    out[n++] = (char)('0' + (i + 1) % 10);
    out[n++] = ' ';
    store_preset_name(i, name);
    if (!store_preset(i)) {
        out[n++] = '-';
        out[n++] = '-';
        out[n++] = '-';
        out[n++] = '-';
    }
    for (k = 0; name[k] && n < 22u; ++k) {
        char ch = name[k];
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 'A');
        }
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' ||
              ch == '.' || ch == '/' || ch == ':' || ch == '+')) {
            ch = '*';
        }
        out[n++] = ch;
    }
    out[n] = 0;
}
__attribute__((unused)) static int fw_preset_start(unsigned profile)
{
    if (capture_client.state || !preset_client_start(&preset_client, &editor, profile)) {
        return 0;
    }
    capture_client.error = 0;
    return 1;
}
unsigned fw_editor_request(uint8_t *p)
{
    midi_service();
    board_auto_service(gp5_ms());
    (void)bypass_ui_intent(gp5_ms());
    unsigned old = preset_client.state;
    unsigned saving = capture_client.state;
    unsigned n;
    fw_recall_finish();
    if (!saving && !old && !global_client.state && !tuner_client.awaiting) {
        n = ir_file_next(&editor, p, gp5_ms());
        if (n) {
            ir_file_client.awaiting = 1;
            return n;
        }
        if (ir_file_client.state) {
            return 0;
        }
    }
    /* The expression pedal next: a WAH sweep or volume swell must follow the foot (one light
     * command). A changed global bypass goes first (global_client_due). */
    if (!saving && !old && !global_client.state && !tuner_client.awaiting &&
        bypass_requested() == ((global_client.dsp_mode & FROST_GLOBAL_BYPASS) != 0) &&
        !global_ana_urgent(&global_client, gp5_ms()) && (int32_t)(gp5_ms() - expr_next_ms) >= 0) {
        unsigned kind = 0;
        /* the volume first: it is the pedal's job while no WAH is on */
        unsigned v = midi_input_volume();
        if (v != vol_sent) {
            kind = 2;
            vol_sending = v;
        } else {
            v = expr_want;
            if (v != 255u && (midi_wah_exp(1) || (int32_t)(gp5_ms() - midi_expression_ms) >=
                                                     (int32_t)FROST_EXPRESSION_REST_MS)) {
                kind = 1;
                expr_want = 255u;
            }
        }
        if (kind) {
            p[0] = 0x52;
            p[1] = 0x7f;
            p[2] = FROST_EXPRESSION_REQUEST_BYTES;
            p[3] = 0;
            frost_wire_put32(p + 4, kind);
            frost_wire_put32(p + 8, v);
            expr_awaiting = kind;
            expr_next_ms = gp5_ms() + FROST_EXPRESSION_MIN_MS;
            return FROST_EXPRESSION_REQUEST_BYTES;
        }
    }
    /* The tuner first (while open, or until the DSP has stopped it). */
    if (!saving && !old && !global_client.state &&
        (view == TUNER || tuner_client.dsp_active || !tuner_client.known) &&
        tuner_client_due(&tuner_client, gp5_ms())) {
        tuner_client.want = view == TUNER;
        n = tuner_client_next(&tuner_client, &editor, p, gp5_ms());
        if (n) {
            tuner_client.awaiting = 1;
            return n;
        }
    }
    /* Global audio settings first, only while nothing else is in flight. */
    if (!saving && !old && global_client_due(&global_client, &editor, gp5_ms())) {
        n = global_client_next(&global_client, &editor, p, gp5_ms());
        if (n) {
            global_client.awaiting = 1;
            return n;
        }
    }
    if (!saving && !old) {
        nam_model_select(&editor);
    }
    n = saving ? capture_client_next(&capture_client, &editor, p, gp5_ms())
               : preset_client_next(&preset_client, &editor, p, gp5_ms());
    if (saving && !capture_client.state && !capture_client.error) {
        changed = editor.revision != capture_client.revision;
    }
    if (old && !preset_client.state && !preset_client.error) {
        changed = editor.revision != preset_client.revision + 1u;
    }
    if (old != preset_client.state || saving != capture_client.state) {
        ++generation;
    }
    return n;
}
unsigned fw_bank_read(const uint8_t *request, unsigned bytes, uint8_t *reply)
{
    return bank_read_command(request, bytes, reply);
}
/* GLOBAL SETTINGS > AUDIO > INSTRUMENT: the INSTR a newly added effect starts with. Picking an
 * effect for a block (here or from the website, 7E 17) arms new_effect; once the pedal's chain
 * shows that effect there, INSTR (a guitar model's trailing switch, engine/library.h) is set to
 * BASS when INSTRUMENT is BASS, and the block is switched on. Effects already in the chain or in
 * presets keep their own INSTR and switch. */
static unsigned new_effect_slot;
static unsigned new_effect_type;
static void arm_new_effect(unsigned slot, unsigned type)
{
    new_effect_slot = type < FROST_EFFECTS ? slot + 1u : 0u;
    new_effect_type = type;
}
#include "live_host.h"
/* 7E 24 reads Global EQ or changes one setting. The reply returns the
 * editable settings even with EQ power off. */
static unsigned global_eq_host(const uint8_t *request, unsigned bytes, uint8_t *reply, unsigned max)
{
    if ((bytes != 2u && bytes != 5u) || max < 22u) {
        return 0;
    }
    unsigned index = bytes == 5u ? request[2] : 0u;
    int value = bytes == 5u ? (int16_t)(request[3] | (request[4] << 8)) : 0;
    reply[0] = 0x7e;
    reply[1] = 0x24;
    reply[2] = 0;
    if (bytes == 5u) {
        if (!boot_load_done || factory_stage || preset_client.state || capture_client.state) {
            return 3u;
        }
        if (index == 0u) {
            if (value < 0 || value > 1) {
                return 3u;
            }
            if (globals.eq_enabled == (unsigned)value) {
                goto read;
            }
            globals.eq_enabled = (unsigned)value;
        } else if (index == 1u) {
            if (value < 0 || value > 3) {
                return 3u;
            }
            if (global_eq_shelves() == (unsigned)value) {
                goto read;
            }
            global_eq_set_shelves((unsigned)value);
        } else {
            if (index >= 14u) {
                return 3u;
            }
            unsigned band = (index - 2u) / 4u;
            unsigned field = (index - 2u) % 4u;
            Parameter desc = global_eq_parameter(band, field);
            FrostGlobalEqBand *b = globals.eq + band;
            if (value < desc.minimum || value > desc.maximum) {
                return 3u;
            }
            if (field == GEQ_SHAPE && b->shape == FROST_GLOBAL_EQ_BELL) {
                return 3u;
            }
            if (field == GEQ_Q && b->shape != FROST_GLOBAL_EQ_BELL) {
                return 3u;
            }
            if (global_eq_value(band, field) == value) {
                goto read;
            }
            global_eq_set_value(band, field, value);
        }
        globals_defer_eq_save(gp5_ms());
        ++generation;
    }
read:
    reply[2] = 1;
    reply[3] = (uint8_t)globals.eq_enabled;
    for (unsigned band = 0; band < 3u; ++band) {
        const FrostGlobalEqBand *b = globals.eq + band;
        uint8_t *at = reply + 4u + 6u * band;
        at[0] = (uint8_t)b->hz;
        at[1] = (uint8_t)(b->hz >> 8);
        at[2] = (uint8_t)b->q;
        at[3] = (uint8_t)(b->q >> 8);
        at[4] = (uint8_t)b->gain_ddb;
        at[5] = b->shape;
    }
    return 22u;
}
/* 7E 25: capability, read status, or CRC-protected metadata-only save.
 * Never accept a raw flash address. Older native records remain playable, but
 * this command operates only on an intact native v4 nine-slot preset. */
static unsigned
preset_color_host(const uint8_t *request, unsigned bytes, uint8_t *reply, unsigned max)
{
    uint32_t r;
    if (FROST_PST_VERSION != 4u || FROST_SLOT_COUNT != 9u || max < 3u) {
        return 0;
    }
    reply[0] = 0x7e;
    reply[1] = 0x25;
    reply[2] = 0;
    if (bytes == 2u && max >= 6u) {
        reply[2] = 1;
        reply[3] = 0x43;
        reply[4] = 0x4c;
        reply[5] = FROST_PRESET_COLORS;
        return 6;
    }
    if (bytes == 3u && max >= 10u) {
        r = store_color_record(request[2]);
        if (!r) {
            return 3;
        }
        reply[2] = 1;
        reply[3] = request[2];
        reply[4] = (uint8_t)store_rec_color(FROST_FILE_AT(r));
        reply[5] = (uint8_t) !!preset_color_busy(gp5_ms());
        frost_wire_put32(reply + 6u, files_word(r + FROST_PST_BYTES - 4u));
        return 10;
    }
    if (bytes == 8u) {
        reply[2] = (uint8_t)preset_color_save(
            request[2], request[3], frost_wire_get32(request + 4u), gp5_ms());
    }
    return 3;
}
unsigned fw_files_host(const uint8_t *request, unsigned bytes, uint8_t *reply, unsigned max)
{
    if (bytes >= 2u && request[0] == 0x7e && request[1] == 0x25) {
        return preset_color_host(request, bytes, reply, max);
    }
    if (bytes >= 2u && request[0] == 0x7e && request[1] == 0x24) {
        return global_eq_host(request, bytes, reply, max);
    }
    if (bytes == 2u && request[0] == 0x7e && request[1] == 0x1e) {
        static const char identity[] = "FROST_FW:" FROST_VERSION;
        unsigned i;
        if (max < 3u + sizeof identity) {
            return 0;
        }
        reply[0] = 0x7e;
        reply[1] = 0x1e;
        reply[2] = 1;
        for (i = 0; i < sizeof identity; ++i) {
            reply[3 + i] = (uint8_t)identity[i];
        }
        return 3u + sizeof identity;
    }
    /* Website recall uses the same mailbox as MIDI PC; no flash writes. */
    if (bytes >= 2u && request[0] == 0x7e && (request[1] == 0x1c || request[1] == 0x1d) &&
        max >= 10u) {
        reply[0] = 0x7e;
        reply[1] = request[1];
        reply[2] = 0;
        if (request[1] == 0x1d && bytes == 3u) {
            reply[2] = (uint8_t)midi_go(request[2]);
            return 3;
        }
        if (request[1] == 0x1c && bytes == 2u) {
            reply[2] = 1;
            reply[3] = (uint8_t)current_preset;
            reply[4] = (uint8_t)midi_preset;
            reply[5] =
                (uint8_t)(preset_client.state || ir_file_client.state || ir_file_client.recover);
            reply[6] = (uint8_t)preset_client.error;
            reply[7] = (uint8_t)midi_bypass;
            reply[8] = (uint8_t)midi_volume;
            reply[9] = (uint8_t)fw_editor_ready();
            return 10;
        }
        return 3;
    }
    if (bytes == 2u && request[0] == 0x7e && request[1] == 0x1b && max >= 8u) {
        setlist_refresh();
        reply[0] = 0x7e;
        reply[1] = 0x1b;
        reply[2] = 1;
        reply[3] = 1;
        reply[4] = (uint8_t)set_count;
        reply[5] = (uint8_t)set_order;
        reply[6] = (uint8_t)set_part;
        reply[7] = (uint8_t)set_pending;
        return 8;
    }
    /* 32p: 7E 1F o0..o5 reorders the live chain (order[position] = slot), the
     * (o0..o(N-1), N = FROST_SLOT_COUNT) same editor route change as POSITION on the pedal;
     * settings stay with their blocks. -> 7E 1F ok */
    if (bytes == 2u + FROST_SLOT_COUNT && request[0] == 0x7e && request[1] == 0x1f && max >= 3u) {
        uint8_t types[FROST_SLOT_COUNT];
        uint8_t order[FROST_SLOT_COUNT];
        unsigned i;
        unsigned mask = 0;
        unsigned ok = 0;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            order[i] = request[2 + i];
            types[i] = editor.types[i];
            if (order[i] < FROST_SLOT_COUNT) {
                mask |= 1u << order[i];
            }
        }
        if (mask == (1u << FROST_SLOT_COUNT) - 1u && editor_editable(&editor) &&
            !ir_file_client.state && !preset_client.state && !capture_client.state) {
            ok = (unsigned)editor_queue_route(&editor, types, order, editor.pre);
            if (ok) {
                changed = 1;
                ++generation;
            }
        }
        reply[0] = 0x7e;
        reply[1] = 0x1f;
        reply[2] = (uint8_t)ok;
        return 3;
    }
    /* 7E 23 reads the live preset's CTL group (bit i = slot i, the pedal's CTL row) -> 7E 23 1 lo
     * hi; 7E 23 lo hi sets the whole group like the CTL row (empty slots dropped; SAVE stores it)
     * -> 7E 23 ok. */
    if ((bytes == 2u || bytes == 4u) && request[0] == 0x7e && request[1] == 0x23 && max >= 5u) {
        unsigned i;
        unsigned ok = 0;
        unsigned mask;
        reply[0] = 0x7e;
        reply[1] = 0x23;
        if (bytes == 2u) {
            ctl_sync();
            reply[2] = 1;
            reply[3] = (uint8_t)ctl_mask;
            reply[4] = (uint8_t)(ctl_mask >> 8);
            return 5;
        }
        if (editor.ready && editor_editable(&editor) && !preset_client.state && !recall_pending) {
            ctl_sync();
            mask = (request[2] | (unsigned)request[3] << 8) & ((1u << FROST_SLOT_COUNT) - 1u);
            for (i = 0; i < FROST_SLOT_COUNT; ++i) {
                if (editor.types[i] == FROST_EMPTY) {
                    mask &= ~(1u << i);
                }
            }
            if (mask != ctl_mask) {
                ctl_mask = mask;
                changed = 1;
            }
            ++generation;
            ok = 1;
        }
        reply[2] = (uint8_t)ok;
        return 3;
    }
    /* 32p: 7E 20 n [name 1..16] saves the live sound as preset n (the pedal's
     * PRESETS -> SAVE), optionally renamed. -> 7E 20 ok.
     * 7E 20 alone: save status -> 7E 20 1 busy error current_preset reason retries
     * (32q: reason 2 busy, 3 revision, 4 checksum, 5 storage, 1 other). */
    if (bytes >= 2u && request[0] == 0x7e && request[1] == 0x20 && max >= 8u) {
        reply[0] = 0x7e;
        reply[1] = 0x20;
        if (bytes == 2u) {
            reply[2] = 1;
            reply[3] = (uint8_t)(capture_client.state != 0);
            if (save_running()) {
                reply[3] = 1;
            }
            reply[4] = (uint8_t)capture_client.error;
            reply[5] = (uint8_t)current_preset;
            reply[6] = (uint8_t)capture_client.reason;
            reply[7] = (uint8_t)capture_client.retries;
            return 8;
        }
        reply[2] = 0;
        if (bytes <= 19u && request[2] < FROST_PRESETS && !capture_client.state) {
            unsigned i;
            unsigned k = 0;
            char label[17];
            for (i = 3; i < bytes; ++i) {
                unsigned c = request[i];
                label[k++] = (char)(c >= 32u && c < 127u ? c : '?');
            }
            label[k] = 0;
            for (i = 0; i < 17u; ++i) {
                store_save_label[i] = label[i];
            }
            if (fw_flash_save(request[2])) {
                capture_client.error = 0;
                reply[2] = 1;
                ++generation;
            } else {
                store_save_label[0] = 0;
            }
        }
        return 3;
    }
    /* 7E 22 i [w] reads the MIDI log (midi_control.h) from entry i (0 = oldest kept), up to 8
     * entries; w = 1: the copy kept when the website connected (what came before it). -> 7E 22 1
     * total(u32) clock(u32) kept first n w sysex(u32) copied_at(u32, ms; 0 = no copy yet), then n x
     * (ms u32, packet 4). Read-only. */
    if ((bytes == 3u || bytes == 4u) && request[0] == 0x7e && request[1] == 0x22 && max >= 23u) {
        unsigned w = bytes == 4u && request[3] == 1u;
        unsigned first = request[2];
        unsigned n;
        unsigned k;
        unsigned o = 23;
        uint32_t total = w ? midi_before_total : midi_log_total;
        uint32_t oldest;
        const FrostMidiLog *log = w ? midi_before : midi_log;
        unsigned kept;
        if (w) {
            kept = midi_before_kept;
        } else {
            kept = total < FROST_MIDI_LOG ? (unsigned)total : FROST_MIDI_LOG;
        }
        oldest = total - kept;
        n = first < kept ? kept - first : 0u;
        if (n > 8u) {
            n = 8u;
        }
        if (o + 8u * n > max) {
            n = (max - o) / 8u;
        }
        reply[0] = 0x7e;
        reply[1] = 0x22;
        reply[2] = 1;
        for (k = 0; k < 4u; ++k) {
            reply[3 + k] = (uint8_t)(total >> (8u * k));
            reply[7 + k] = (uint8_t)(midi_log_clock >> (8u * k));
            reply[15 + k] = (uint8_t)(midi_log_sysex >> (8u * k));
            reply[19 + k] = (uint8_t)(midi_before_at >> (8u * k));
        }
        reply[11] = (uint8_t)kept;
        reply[12] = (uint8_t)first;
        reply[13] = (uint8_t)n;
        reply[14] = (uint8_t)w;
        for (k = 0; k < n; ++k) {
            const FrostMidiLog *e = &log[(oldest + first + k) % FROST_MIDI_LOG];
            unsigned b;
            for (b = 0; b < 4u; ++b) {
                reply[o + b] = (uint8_t)(e->ms >> (8u * b));
            }
            for (b = 0; b < 4u; ++b) {
                reply[o + 4u + b] = e->p[b];
            }
            o += 8u;
        }
        return o;
    }
    /* 7E 14..18: live editing (website) */
    {
        unsigned n = live_host(request, bytes, reply, max);
        if (n) {
            return n;
        }
    }
#ifdef FROST_IR_LINK
    if (bytes == 2 && request[0] == 0x7e && request[1] == 0x13) {
        return irl_host_status(reply, max); /* read-only */
    }
#endif
    {
        unsigned n = frost_files_host(request, bytes, reply, max);
        if (n) {
            ++generation;
        }
        return n;
    }
}
/* The JOIN picked on the pedal (join_slot = slot + 1): once the route is in, DRY and WET go from
 * their 50 / 50 to 100. Anything else in that block by then (a refused route, another preset) drops
 * it, untouched. */
static unsigned instr_index(unsigned type)
{
    const FrostControlEffect *e = frost_control_find(type);
    unsigned p;
    if (!e) {
        return FROST_PARAMETERS;
    }
    for (p = 0; p < e->count; ++p) {
        const char *s = e->p[p].name;
        if (s[0] == 'I' && s[1] == 'N' && s[2] == 'S' && s[3] == 'T' && s[4] == 'R' && !s[5]) {
            return p;
        }
    }
    return FROST_PARAMETERS;
}
static void new_effect_defaults(void)
{
    unsigned s = new_effect_slot - 1u;
    unsigned p;
    if (!new_effect_slot) {
        return;
    }
    if (!editor_editable(&editor)) {
        return; /* also while the route is on its way: the chain read after it settles */
    }
    if (editor.types[s] != new_effect_type) {
        /* the route was refused or replaced */
        new_effect_slot = 0;
        return;
    }
    if (globals.bass_input) {
        p = instr_index(new_effect_type);
        if (p < FROST_PARAMETERS && editor_integer(&editor, s, p) != 1 &&
            !editor_queue_parameter(&editor, s, p, 1)) {
            return; /* refused now: try at the next reply */
        }
    }
    if (!editor.desired_enabled[s] && !editor_queue_enable(&editor, s, 1)) {
        return;
    }
    new_effect_slot = 0;
}
static unsigned join_slot;
static void join_levels(void)
{
    unsigned s = join_slot - 1u;
    const uint32_t half = editor_bits(50.0f);
    if (!join_slot || !editor_editable(&editor)) {
        return;
    }
    if (editor.types[s] == FROST_RAINSEL && editor.current[s][0] == half &&
        editor.current[s][1] == half &&
        chain_split_open(editor.types, editor.order, FROST_SLOT_COUNT, s) &&
        !(editor_queue_parameter(&editor, s, 0, 100) &&
          editor_queue_parameter(&editor, s, 1, 100))) {
        return;
    }
    join_slot = 0;
}
int fw_editor_reply(const uint8_t *p, unsigned n)
{
    unsigned old_type = editor.types[selected];
    unsigned had_snapshot = editor.initialized;
    unsigned quick = preset_client.quick;
    uint32_t old_revision = editor.revision;
    int result;
    if (ir_file_client.awaiting) {
        result = ir_file_reply(&editor, p, n);
        ++generation;
        return result;
    }
    if (expr_awaiting) {
        /* A lost or refused WAH position is not resent: the pedal's next move sends a newer
         * one. The input volume counts as sent only once applied (else it is retried). */
        int ok = p && n >= FROST_EXPRESSION_REPLY_BYTES && p[0] == 0x52 && p[1] == 0x7f;
        if (ok && expr_awaiting == 2u && frost_wire_get32(p + 4) == FROST_SLOT_APPLIED) {
            vol_sent = vol_sending;
        }
        expr_awaiting = 0;
        return ok;
    }
    if (tuner_client.awaiting) {
        result = tuner_client_reply(&tuner_client, p, n, globals.tuner_ref);
        if (result || view == TUNER) {
            ++generation;
        }
        return result;
    }
    if (global_client.awaiting) {
        if (global_client.saved[0] == 0x54u && editor_transport_status == 0x14u &&
            !global_client.ana_supported) {
            global_client.ana_unsupported = 1u;
        }
        result = global_client_reply(&global_client, p, n, gp5_ms());
        ++generation;
        if (global_client.eq_refused) {
            popup_kind = global_client.eq_refused == 2u ? 7u : 6u;
            global_client.eq_refused = 0;
            popup_until = gp5_ms() + FROST_POPUP_MS;
        }
        return result;
    }
    if (preset_client.state == PRESET_QUICK_PROBE && editor_transport_status == 0x14u) {
        /* An explicit old-firmware ACK means this endpoint is unsupported.
         * A timeout alone must not disable fast recall for this whole boot. */
        preset_client.quick_known = 2;
        preset_client.quick = 0;
        preset_client.state = PRESET_DISCOVER;
        preset_client.awaiting = 0;
        preset_client.pending = 0;
    }
    result = capture_client.state ? capture_client_reply(&capture_client, &editor, p, n, gp5_ms())
                                  : preset_client_reply(&preset_client, &editor, p, n, gp5_ms());
    if (quick && !preset_client.quick) {
        unsigned i;
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            ir_file_client.held_cab[i] = 64;
        }
        ir_file_client.next_check = 0;
    }
    if (had_snapshot && editor.ready && (view == PARAMETERS || view == VALUE) &&
        old_type != editor.types[selected]) {
        view = PARAMETERS;
        parameter = 0;
        param_head = 0;
    }
    if (had_snapshot && editor.ready && editor.revision != old_revision) {
        changed = 1;
    }
    join_levels();
    new_effect_defaults();
    ++generation;
    return result;
}
static void settings_leave(void);
static void settings_up(void);
/* Footswitch outside the home screens and tuner: one level back, like the
 * BACK rows. A parameter value is already applied while turning; a pending
 * TYPE/POSITION/CAB/REMOVE choice or a confirmation is cancelled. Leaving
 * Global settings saves them, as its BACK row does. */
static void foot_back(void)
{
    switch (view) {
    case SETTINGS:
        settings_up();
        break;
    case SETTINGS_VALUE:
    case SETTINGS_CONFIRM:
        view = SETTINGS;
        settings_confirm = 0;
        factory_stage = 0;
        break;
    case PRESETS:
        view = presets_from_home ? home_view() : PARAMETERS;
        presets_from_home = 0;
        break;
    case VALUE:
    case TYPE_CATEGORY:
        view = PARAMETERS;
        break;
    case TYPE_MODEL:
        view = TYPE_CATEGORY;
        break;
    case PRESET_CONFIRM:
        view = PRESETS;
        break;
    case FROST_PRESET_COLOR:
        view = PRESET_CONFIRM;
        preset_color_notice = 0;
        break;
    case PRESET_NAME:
        view = PRESET_CONFIRM;
        name_notice = 0;
        break; /* nothing saved */
    case NAM_LIST:
    case IR_LIST:
        view = PARAMETERS;
        break;
    case FROST_BOARD_CTL_LIST:
        view = FROST_PEDALBOARD;
        break;
    default:
        view = home_view();
        break; /* PARAMETERS */
    }
}
static void foot_press(uint32_t now)
{
    unsigned mode;
    unsigned held;
#ifdef FROST_BOOT_SPLASH
    if (!boot_complete) {
        return;
    }
#endif
    if ((preset_client.state && view != TUNER) || capture_client.state ||
        (ir_file_client.state && view != PRESET_HOME)) {
        return;
    }
    last_input_ms = now;
    if (view == TUNER) {
        view = tuner_home;
        tuner_client.want = 0;
        if (tuner_ref_dirty && globals_save(now)) {
            tuner_ref_dirty = 0;
        }
        ++generation;
        return;
    }
    if (!is_home_view(view)) {
        foot_back();
        ++generation;
        return;
    }
    /* Dedicated whole-pedal mode wins over home-specific actions and tap tempo.
     * Commit only on a debounced short release; a long hold never changes bypass. */
    if (view == FROST_PEDALBOARD) {
        foot_held = 0;
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 1u + selected;
        ctl_pending = board_group ? FROST_FOOT_BOARD_GROUP_PENDING : FROST_FOOT_BOARD_PENDING;
        tap_pending = 0;
        tap_mode = 0;
        return;
    }
    if ((globals.footswitch_ctl == FROST_FOOT_BYPASS && !board_mode()) ||
        (board_mode() && view == PRESET_HOME)) {
        foot_held = 0;
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 0;
        ctl_pending = FROST_FOOT_BYPASS;
        tap_pending = 0;
        tap_mode = 0;
        return;
    }
    if (tap_mode && tap_slot != selected) {
        tap_mode = 0;
        ++generation;
    }
    if (view == SETLIST_HOME) {
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 0;
        return;
    }
    mode = foot_mode();
    foot_held = 0;
    /* LATCH toggles HOLD on release, whatever the press's length (foot_hold_tick) */
    held = mode && mode != 3u;
    /* CTL and A/B modes, on release: the home chain only; STOMP always switches the selected
     * block */
    if (globals.footswitch_ctl && view == CHAIN) {
        ctl_sync();
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 0;
        ctl_pending = globals.footswitch_ctl;
        return;
    }
    if (tap_tempo_on() && !mode && (view == CHAIN || view == STOMP) &&
        tap_param(editor.types[selected]) >= 0) {
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 0;
        tap_pending = 1;
        tap_press_ms = now;
        return; /* 32v: tap on release, on/off on hold */
    }
    /* hold: tuner or back (FOOTSWITCH -> HOLD) */
    if (is_home_view(view) && !(view != PRESET_HOME && held)) {
        foot_down = 1;
        foot_long = 0;
        foot_down_ms = now;
        foot_pending = 0;
        if (view == PRESET_HOME) {
            return; /* next preset on release */
        }
        /* toggled on a short release; a hold (tuner or back) cancels it */
        foot_pending = 1u + selected;
        return;
    }
    if (mode == 1) {
        if (editor_queue_parameter(&editor, selected, 3, 1)) {
            foot_held = 1 + selected;
            changed = 1;
            ++generation;
        }
        return;
    }
    if (mode == 2) {
        if (editor_queue_enable(&editor, selected, 1)) {
            foot_held = 1 + selected;
            changed = 1;
            ++generation;
        }
        return;
    }
    if (mode == 4) {
        if (freeze_hold(selected, 1)) {
            foot_held = 1 + selected;
            changed = 1;
            ++generation;
        }
        return;
    }
    if (editor_queue_enable(&editor, selected, !editor.desired_enabled[selected])) {
        changed = 1;
        ++generation;
    }
}
/* FOOTSWITCH -> FOOTSW = A/B: a tap goes to the preset loaded before this one, however it was
 * loaded, and the next tap comes back. With none yet (or erased since), the next stored preset. A
 * tap while a preset waits to load cancels it: back to the one playing. */
static unsigned ab_target(void)
{
    if (midi_preset < FROST_PRESETS) {
        return current_preset;
    }
    return ab_preset < FROST_PRESETS && ab_preset != current_preset && store_preset(ab_preset)
               ? ab_preset
               : preset_step(current_preset, 1);
}
/* FOOTSWITCH -> HOLD = BACK: a footswitch hold on any home screen steps back once in the LIST: the
 * previous song part when LIST is SETLIST (or on the song card), else the previous place, empty or
 * not. The view stays. A song picked with PARA is dropped instead. HOLD = SONG starts the picked
 * song or the next one; with no setlist in use it is the tuner. */
static int foot_on_setlist(void)
{
    return view == SETLIST_HOME || (view != PRESET_HOME && globals.list_mode == LIST_SETLIST);
}
static void foot_hold_back(void)
{
    if (!foot_on_setlist()) {
        midi_step_preset(-1);
        return;
    }
    if (set_picking) {
        setlist_unpick();
    } else {
        setlist_step(-1, 0);
    }
}
/* Footswitch hold, from fw_draw and again on release (a release can come
 * before the next draw). A hold (tuner or back) drops the pending bypass toggle, so
 * a hold never switches the selected block, not even briefly. */
static void foot_hold_tick(uint32_t now)
{
    if (!foot_down || foot_long) {
        return;
    }
    if (tap_pending) {
        if ((uint32_t)(now - foot_down_ms) < FROST_TAP_HOLD_MS) {
            return;
        }
        foot_long = 1;
        tap_mark = 0;
        tap_count = 0;
        tap_mode = 0; /* 32v: hold = on/off; ends a tap run */
        if (editor_queue_enable(&editor, selected, !editor.desired_enabled[selected])) {
            changed = 1;
        }
        ++generation;
        return;
    }
    if (!is_home_view(view) || (uint32_t)(now - foot_down_ms) < FROST_LONG_PRESS_MS) {
        return;
    }
    /* FOOT=LATCH on FREEZE or a momentary effect: the footswitch belongs to its HOLD, so a long
     * press is a press like any other (HOLD toggles on release) and never opens the tuner or steps
     * back: the tuner mutes the pedal, and a player keeps the switch down in time with the music
     * (2026-12-16). */
    if (ctl_pending != FROST_FOOT_BOARD_PENDING && ctl_pending != FROST_FOOT_BOARD_GROUP_PENDING &&
        foot_pending && foot_latch(foot_pending - 1u)) {
        return;
    }
    foot_long = 1;
    foot_pending = 0;
    if (ctl_pending == FROST_FOOT_BYPASS || ctl_pending == FROST_FOOT_BOARD_PENDING ||
        ctl_pending == FROST_FOOT_BOARD_GROUP_PENDING || board_mode()) {
        tuner_home = view;
        view = TUNER;
        tuner_client.want = 1;
        tuner_client.have = 0;
        tuner_ref_unlocked = 0;
    } else if (globals.foot_hold == HOLD_BACK) {
        foot_hold_back();
    } else if (globals.foot_hold == HOLD_SONG && set_count && foot_on_setlist()) {
        if (!setlist_start_pick()) {
            setlist_step(1, 1);
        }
    } else {
        tuner_home = view;
        view = TUNER;
        tuner_client.want = 1;
        tuner_client.have = 0;
        tuner_ref_unlocked = 0;
    }
    ++generation;
}
/* A short release commits the pending bypass toggle; release also ends a
 * momentary action started by fw_foot on the same block. */
static void foot_release(void)
{
    unsigned slot;
    if (foot_down) {
        foot_hold_tick(gp5_ms());
        foot_down = 0;
        if (ctl_pending == FROST_FOOT_BOARD_GROUP_PENDING) {
            ctl_pending = 0;
            foot_pending = 0;
            if (!foot_long && view == FROST_PEDALBOARD) {
                board_ctl_apply(1u);
            }
            foot_long = 0;
            return;
        }
        if (ctl_pending == FROST_FOOT_BOARD_PENDING) {
            slot = foot_pending ? foot_pending - 1u : FROST_SLOT_COUNT;
            foot_pending = 0;
            ctl_pending = 0;
            if (!foot_long && view == FROST_PEDALBOARD && slot < FROST_SLOT_COUNT &&
                editor_editable(&editor) &&
                editor_queue_enable(&editor, slot, !editor.desired_enabled[slot])) {
                changed = 1;
                ++generation;
            }
            foot_long = 0;
            return;
        }
        if (ctl_pending == FROST_FOOT_BYPASS) {
            ctl_pending = 0;
            if (!foot_long && is_home_view(view) &&
                ((!board_mode() && globals.footswitch_ctl == FROST_FOOT_BYPASS) ||
                 (board_mode() && view == PRESET_HOME))) {
                global_bypass_request(!midi_bypass, gp5_ms());
            }
            foot_long = 0;
            return;
        }
        if (ctl_pending == FOOT_AB) {
            ctl_pending = 0;
            if (!foot_long && view == CHAIN && midi_go(ab_target())) {
                ++generation;
            }
            foot_long = 0;
            return;
        }
        if (ctl_pending) {
            unsigned i;
            unsigned mask = 0;
            unsigned targets = 0;
            ctl_pending = 0;
            if (!foot_long && (view == CHAIN || view == STOMP) && editor_editable(&editor)) {
                ctl_sync();
                for (i = 0; i < FROST_SLOT_COUNT; ++i) {
                    if (editor.types[i] != FROST_EMPTY) {
                        if (editor.desired_enabled[i]) {
                            mask |= 1u << i;
                        }
                        targets |= ctl_mask & (1u << i);
                    }
                }
                if (targets && editor_queue_mask(&editor, mask ^ targets)) {
                    changed = 1;
                }
                ++generation;
            }
            foot_long = 0;
            return;
        }
        if (tap_pending) {
            tap_pending = 0;
            if (!foot_long) {
                tap_press(tap_press_ms);
            }
            foot_long = 0;
            return;
        } /* 32v: a short press is a tap */
        if (foot_pending) {
            slot = foot_pending - 1u;
            foot_pending = 0;
            if (!foot_long && (view == CHAIN || view == STOMP)) {
                if (foot_latch(slot)) { /* HOLD LATCH: a press of any length toggles HOLD */
                    if (freeze_hold(slot,
                                    foot_parameter(slot,
                                                   editor.types[slot],
                                                   hold_index(editor.types[slot])) != 1)) {
                        changed = 1;
                        ++generation;
                    }
                } else if (editor_queue_enable(&editor, slot, !editor.desired_enabled[slot])) {
                    changed = 1;
                    ++generation;
                }
            }
        }
        if (!foot_long && view == SETLIST_HOME && !setlist_start_pick()) {
            setlist_step(1, 0);
        }
        if (!foot_long && view == PRESET_HOME) {
            midi_step_preset(1);
            ++generation;
        }
        foot_long = 0;
        return;
    }
    if (!foot_held) {
        return;
    }
    slot = foot_held - 1u;
    foot_held = 0;
    if (editor.types[slot] == FROST_DD3) {
        (void)editor_queue_parameter(&editor, slot, 3, 0);
    } else if (editor.types[slot] == FROST_VB2) {
        (void)editor_queue_enable(&editor, slot, 0);
    } else if (hold_foot(editor.types[slot])) {
        (void)freeze_hold(slot, 0);
    }
    changed = 1;
    ++generation;
}
/* Footswitch debounce. The platform reports every raw level change of the
 * switch, contact bounce included. The old filter only spaced presses 35 ms
 * apart, so a bounce on RELEASE (press, hold > 35 ms, release, bounce-press)
 * was a second press: the block toggled twice and went back to its previous
 * state, mostly with fast repeated presses. Now each edge acts at once, then
 * the switch is locked for FROST_FOOT_DEBOUNCE_MS; a level that differs when
 * the lock ends (a very short tap's release) is applied from fw_draw. */
#ifndef FROST_FOOT_DEBOUNCE_MS
#define FROST_FOOT_DEBOUNCE_MS 35u
#endif
static void foot_debounce(uint32_t now)
{
    uint32_t open;
    if (foot_raw == foot_state || (uint32_t)(now - foot_edge_ms) < FROST_FOOT_DEBOUNCE_MS) {
        return;
    }
    /* a held-back edge counts from when it could act */
    open = foot_edge_ms + FROST_FOOT_DEBOUNCE_MS;
    foot_state = foot_raw;
    foot_edge_ms = (int32_t)(foot_raw_ms - open) > 0 ? foot_raw_ms : open;
    if (foot_state) {
        foot_press(now);
    } else {
        foot_release();
    }
}
void fw_foot(void)
{
    uint32_t now = gp5_ms();
    foot_debounce(now); /* a held-back edge first */
    if (foot_raw && foot_state) {
        foot_state = 0;
        foot_release();
    } /* no release reported (host benches) */
    foot_raw = 1;
    foot_raw_ms = now;
    foot_debounce(now);
}
void fw_foot_release(void)
{
    uint32_t now = gp5_ms();
    foot_debounce(now);
    foot_raw = 0;
    foot_raw_ms = now;
    foot_debounce(now);
}
static void settings_open(void)
{
    view = SETTINGS;
    settings_select(SM_TOP, 0);
    settings_confirm = 0;
    factory_stage = 0;
}
/* One level up: a submenu returns to its entry in the parent; the top saves and leaves. */
static void settings_up(void)
{
    unsigned parent = settings_menu == SM_EQ ? SM_AUDIO : SM_TOP;
    unsigned i;
    unsigned want = settings_menu_entry(settings_menu);
    if (settings_menu == SM_TOP) {
        settings_leave();
        return;
    }
    for (i = 0; i < settings_count(parent); ++i) {
        if (settings_at(parent, i) == want) {
            break;
        }
    }
    settings_select(parent, i);
}
static void settings_leave(void)
{
    board_group = 0;
    if (settings_dirty || last_preset_dirty) {
        if (current_preset >= FROST_PRESETS || store_preset(current_preset)) {
            globals.last_preset = current_preset;
        }
        if (globals_save(gp5_ms())) {
            last_preset_dirty = 0;
            settings_dirty = 0;
        }
    }
    view = home_view();
}
/* The factory reset holds the main loop, so it draws its own screen: all of it first, then the
 * bar's band as it grows. */
static void globals_erase_screen(unsigned done, unsigned total)
{
    static unsigned shown;
    unsigned y;
    unsigned w = done < total ? done * 126u / total : 126u;
    if (done && w == shown) {
        return;
    }
    shown = w;
    if (!done) {
        rect(0, 0, 160, 80, BG);
        text_bold(21, 10, "RESET IN PROGRESS", LIST_ALERT);
        text_center(27, "PLEASE WAIT", INK, 2);
        rect(15, 48, 130, 8, WIRE);
        rect(16, 49, 128, 6, BG);
        text_center(66, "KEEP THE POWER ON", MUTED, 1);
    }
    rect(17, 50, (int)w, 4, FOCUS);
    for (y = done ? 48u : 0u; y < (done ? 56u : 80u); y += 8u) {
        band_sent[y >> 3] = band_hash(framebuffer + y * 160u);
        gp5_blit(0, y, 160, 8, framebuffer + y * 160u);
    }
}
static void settings_press(void)
{
    if (view == SETTINGS) {
        unsigned entry = settings_entry();
        if (entry >= SE_AUDIO) {
            settings_select(settings_submenu(entry), 0);
        } else if (settings_row == SET_BACK) {
            settings_up();
        } else if (settings_row == SET_VERSION || settings_row == SET_FIRMWARE) {
        } else if (settings_row == SET_RESET || settings_row == SET_FACTORY) {
            view = SETTINGS_CONFIRM;
            settings_confirm = 0;
            factory_stage = 0;
        } else {
            view = SETTINGS_VALUE;
        }
    } else if (view == SETTINGS_VALUE) {
        view = SETTINGS;
    } else { /* SETTINGS_CONFIRM: choice 0 = CANCEL */
        if (!settings_confirm) {
            view = SETTINGS;
            return;
        }
        if (settings_row == SET_FACTORY && !factory_stage) {
            factory_stage = 1;
            settings_confirm = 0;
            return;
        } /* asks twice */
        if (settings_row == SET_FACTORY) {
            globals_factory_erase();
            current_preset = 255;
            save_writing = 255;
            save_held = 255;
#ifdef FROST_FACTORY_PRESETS
            factory_store_init();
            boot_load_done = 0;
#endif
        } else {
            unsigned keep = globals.last_preset;
            unsigned factory = globals.factory_state;
            globals_defaults(&globals);
            globals.last_preset = keep;
            globals.factory_state = factory;
        }
        globals_apply_backlight();
        globals_apply_direct_monitor();
        globals_apply_bluetooth();
        settings_dirty = 1;
        (void)globals_save(gp5_ms());
        settings_dirty = 0;
        view = SETTINGS;
        settings_confirm = 0;
        factory_stage = 0;
    }
}
static void settings_turn(int d)
{
    if (view == SETTINGS) {
        int n = (int)settings_count(settings_menu);
        settings_select(settings_menu, (unsigned)(((int)settings_pos + d % n + n) % n));
        return;
    }
    if (view == SETTINGS_CONFIRM) {
        settings_confirm = (unsigned)(((int)settings_confirm + d % 2 + 2) % 2);
        return;
    }
    unsigned eq_band;
    unsigned field;
    if (global_eq_control(settings_row, &eq_band, &field)) {
        const Parameter p = global_eq_parameter(eq_band, field);
        int v = global_eq_value(eq_band, field) + p.step * d;
        global_eq_set_value(eq_band,
                            field,
                            v < p.minimum   ? p.minimum
                            : v > p.maximum ? p.maximum
                                            : v);
        settings_dirty = 1;
        return;
    }
    switch (settings_row) {

    case SET_EQ_POWER:
        if (d % 2) {
            globals.eq_enabled ^= 1u;
        }
        break;
    case SET_EQ_SHELVES: {
        const unsigned current = global_eq_shelves();
        global_eq_set_shelves((unsigned)((int)(current > 3u ? 0u : current) + d % 4 + 4) % 4);
        break;
    }
    case SET_IN_GAIN: {
        int v = globals.in_gain_db + d;
        if (v < -20) {
            v = -20;
        } else if (v > 20) {
            v = 20;
        }
        globals.in_gain_db = v;
        break;
    }
    case SET_OUT_LEVEL: {
        int v = (int)globals.out_level + d;
        globals.out_level = (unsigned)(v < 0 ? 0 : v > 100 ? 100 : v);
        break;
    }
    case SET_OUT_MODE:
        globals.out_mode = (unsigned)(((int)globals.out_mode + d % 3 + 3) % 3);
        break;
    case FROST_SET_ARTWORK:
        if (d % 2) {
            globals.artwork_off = !globals.artwork_off;
        }
        break;
    case FROST_SET_BYPASS_TYPE:
        if (d % 2) {
            globals.analog_bypass = !globals.analog_bypass;
            global_client.ana_failed = 0;
            global_client.ana_next = gp5_ms();
        }
        break;
    case SET_CAB:
        globals.cab_override = (unsigned)(((int)globals.cab_override + d % 2 + 2) % 2);
        break;
    case SET_DIRECT_MONITOR:
        globals.direct_monitor = (unsigned)(((int)direct_monitor_now() + d % 2 + 2) % 2);
        globals_apply_direct_monitor();
        break;
    case SET_USB_REC:
        if (d % 2) {
            globals.usb_rec = !globals.usb_rec;
        }
        break;
    case SET_INSTRUMENT:
        if (d % 2) {
            globals.bass_input = !globals.bass_input;
        }
        break; /* sent with the output flags (global_output_flags) */
    case SET_BLUETOOTH:
        globals.bluetooth = (unsigned)(((int)globals.bluetooth + d % 2 + 2) % 2);
        globals_apply_bluetooth();
        break;
    case SET_BRIGHT: {
        int v = (int)globals.brightness + 10 * d;
        globals.brightness = (unsigned)(v < 0 ? 0 : v > 100 ? 100 : v);
        globals_apply_backlight();
        break;
    }
    case SET_HOME: {
        const unsigned homes[3] = {HOME_CHAIN, HOME_STOMP, FROST_HOME_PEDALBOARD};
        int at = 0;
        if (globals.home == FROST_HOME_PEDALBOARD) {
            at = 2;
        } else if (globals.home == HOME_STOMP) {
            at = 1;
        }
        globals.home = homes[(at + d % 3 + 3) % 3];
        board_group = 0;
        break;
    }
    case SET_LIST:
        if (d % 2) {
            globals.list_mode = globals.list_mode == LIST_SETLIST ? LIST_PRESETS : LIST_SETLIST;
        }
        break;
    case SET_LOOP:
        if (d % 2) {
            globals.set_loop = globals.set_loop == LOOP_SETLIST ? LOOP_SONG : LOOP_SETLIST;
        }
        break;
    case SET_HOLD:
        if (globals.home != FROST_HOME_PEDALBOARD && globals.footswitch_ctl != FROST_FOOT_BYPASS) {
            globals.foot_hold =
                (unsigned)(((int)globals.foot_hold + d % (int)HOLDS + (int)HOLDS) % (int)HOLDS);
        }
        break;
    case SET_TAP_NOTE:
        globals.tap_note = (unsigned)(((int)tap_note_now() + d % 3 + 3) % 3);
        midi_tap_note = 255u;
        break;
    case SET_TEMPO_LIGHT:
        globals.tempo_light = (unsigned)(((int)globals.tempo_light + d % 2 + 2) % 2);
        break;
    case SET_TAP_TEMPO:
        globals.tap_tempo = (unsigned)(((int)tap_tempo_on() + d % 2 + 2) % 2);
        midi_tap_tempo = 255u;
        if (!globals.tap_tempo) {
            tap_mode = 0;
        }
        break;
    case SET_FOOTSWITCH:
        if (globals.home == FROST_HOME_PEDALBOARD) {
            break;
        }
        if (globals.home == HOME_STOMP) {
            if (d % 2) {
                globals.footswitch_ctl =
                    globals.footswitch_ctl == FROST_FOOT_BYPASS ? FOOT_BLOCK : FROST_FOOT_BYPASS;
            }
        } else {
            globals.footswitch_ctl =
                (unsigned)(((int)globals.footswitch_ctl + d % (int)FROST_FOOT_MODES +
                            (int)FROST_FOOT_MODES) %
                           (int)FROST_FOOT_MODES);
        }
        tap_mode = 0;
        break;
    case SET_TAP_TARGET:
        globals.tap_target = (unsigned)(((int)tap_target_now() + d % 2 + 2) % 2);
        midi_tap_target = 255u;
        break;
    case SET_LED_ON:
        globals.led_on =
            (unsigned)(((int)globals.led_on + d % FROST_LED_ON_CHOICES + FROST_LED_ON_CHOICES) %
                       FROST_LED_ON_CHOICES);
        break;
    case SET_LED_OFF:
        globals.led_off =
            (unsigned)(((int)globals.led_off + d % FROST_LED_OFF_CHOICES + FROST_LED_OFF_CHOICES) %
                       FROST_LED_OFF_CHOICES);
        break;
    case SET_CHAIN:
        globals.chain_size = (unsigned)(((int)globals.chain_size + d % 3 + 3) % 3);
        break;
    default:
        return;
    }
    settings_dirty = 1;
}
/* PARA through the LIST screen (preset or setlist, full screen), then the blocks in chain order,
 * round again: turning past the last block (or back from block 1) shows the LIST screen; turning on
 * from it, the blocks of its home. */
static void home_turn(int detents)
{
    if (view == FROST_PEDALBOARD || (view == PRESET_HOME && list_base == FROST_PEDALBOARD)) {
        unsigned items[FROST_SLOT_COUNT];
        unsigned count = 0;
        unsigned at = 0;
        unsigned i;
        unsigned mask = chain_shown();
        for (i = 0; i < FROST_SLOT_COUNT; ++i) {
            unsigned sl = editor.order[i];
            if ((mask >> sl) & 1u) {
                if (sl == selected) {
                    at = count;
                }
                items[count++] = sl;
            }
        }
        int total = (int)count + 2;
        int pos = (int)at + 2;
        if (view == PRESET_HOME) {
            pos = 0;
        } else if (board_group) {
            pos = 1;
        }
        pos = (pos + detents % total + total) % total;
        if (!pos) {
            view = PRESET_HOME;
            list_base = FROST_PEDALBOARD;
            board_group = 0;
        } else {
            view = FROST_PEDALBOARD;
            board_group = pos == 1;
            if (pos > 1 && count) {
                selected = items[pos - 2];
            }
        }
        return;
    }
    int n = (int)FROST_SLOT_COUNT + 1;
    int list = view == PRESET_HOME || view == SETLIST_HOME;
    int pos = list ? 0 : (int)editor_position(selected) + 1;
    unsigned only = view == CHAIN || (list && list_base == CHAIN) ? chain_only() : 0u;
    if (!only) {
        only = chain_shown(); /* the hidden empty slots are skipped */
    }
    {
        int step = detents > 0 ? 1 : -1;
        int k = detents > 0 ? detents : -detents;
        k %= n;
        while (k--) {
            do {
                pos = (pos + step + n) % n;
            } while (pos && !((only >> editor.order[pos - 1]) & 1u));
        }
    }
    chain_head = 0;
    if (!pos) {
        if (!list) {
            list_base = view;
            view = list_view();
        }
    } else {
        if (list) {
            view = list_base == FROST_PEDALBOARD ? FROST_PEDALBOARD
                   : list_base == STOMP          ? STOMP
                                                 : CHAIN;
        }
        selected = editor.order[pos - 1];
    }
}
void fw_para_release(void)
{
    if (!para_down) {
        return;
    }
    para_down = 0;
    if (para_long || !is_home_view(view)) {
        para_long = 0;
        return;
    }
    if (view == PRESET_HOME) {
        /* the preset list */
        chain_head = 0;
        presets_from_home = 1;
        view = PRESETS;
        preset_choice = current_preset < FROST_PRESETS ? current_preset : 0u;
    } else if (view == SETLIST_HOME) {
        /* the picked song, else the chain from block 1 */
        if (!setlist_start_pick()) {
            home_turn(1);
        }
    } else if ((view == CHAIN || view == STOMP) && chain_head) {
        /* the title bar / STOMP's preset screen: the preset list */
        chain_head = 0;
        presets_from_home = 1;
        view = PRESETS;
        preset_choice = current_preset < FROST_PRESETS ? current_preset : 0u;
    } else if (view == FROST_PEDALBOARD && board_group) {
        view = FROST_BOARD_CTL_LIST;
        board_ctl_pos = 0;
        ctl_sync();
    } else {
        /* chain and stomp: the block menu, on the effect (a press picks another) */
        view = PARAMETERS;
        parameter = 0;
        param_head = 1;
    }
    ++generation;
}
/* PRESETS -> NAME: the editor opens with the stored name (uppercase, characters the list cannot
 * show as '*'); an empty slot, or a preset that still has its automatic name, opens empty (the
 * automatic name shows dim). */
static void name_open(void)
{
    char auto_name[17];
    unsigned k;
    store_preset_name(preset_choice, name_text);
    store_auto_name(preset_choice, auto_name);
    if (same(name_text, auto_name)) {
        name_text[0] = 0;
    }
    for (k = 0; name_text[k]; ++k) {
        char ch = name_text[k];
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 'A');
        }
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' ||
              ch == '.' || ch == '/' || ch == ':' || ch == '+')) {
            ch = '*';
        }
        name_text[k] = ch;
    }
    name_len = k;
    name_pick = 0;
    name_notice = 0;
    view = PRESET_NAME;
}
/* OK: trailing spaces dropped; an empty name is the automatic one. A stored preset is renamed in
 * place (its sound is not touched) and the list shows it; an empty slot saves the live sound there
 * under the name, as SAVE does. */
static void name_finish(void)
{
    char label[17];
    unsigned k;
    unsigned n = name_len;
    while (n && name_text[n - 1u] == ' ') {
        --n;
    }
    for (k = 0; k < n; ++k) {
        label[k] = name_text[k];
    }
    label[n] = 0;
    if (!n) {
        store_auto_name(preset_choice, label);
    }
    if (store_preset(preset_choice)) {
        if (store_rename_preset(preset_choice, label, gp5_ms())) {
            view = PRESETS;
            save_writing = preset_choice;
        } else {
            name_notice = "NOT SAVED - TRY AGAIN";
        }
        return;
    }
    for (k = 0; k < 17u; ++k) {
        store_save_label[k] = label[k];
    }
    if (fw_flash_save(preset_choice)) {
        view = home_view();
    } else {
        store_save_label[0] = 0;
        name_notice = "NOT SAVED - TRY AGAIN";
    }
}
static void name_press(void)
{
    name_notice = 0;
    if (name_pick == NAME_OK) {
        name_finish();
        return;
    }
    if (name_pick == NAME_DEL) {
        if (name_len) {
            name_text[--name_len] = 0;
        }
        return;
    }
    if (name_pick == NAME_AUTO) {
        store_auto_name(preset_choice, name_text);
        name_len = length(name_text);
        name_pick = NAME_OK; /* one more press saves it */
        return;
    }
    if (name_len >= FROST_PST_NAME) {
        name_notice = "16 CHARACTERS MAX";
        return;
    }
    name_text[name_len++] = name_chars[name_pick];
    name_text[name_len] = 0;
}
/* Picking another effect for the selected block: the list of its category's effects, on the one it
 * has (BACK there goes up to the categories); an empty block starts at the categories. */
static void open_picker(void)
{
    unsigned t = editor.types[selected];
    unsigned i;
    unsigned n;
    pick_category = frost_type_category(t);
    pick_model = 0; /* back out unchanged: on the effect again */
    if (t == FROST_EMPTY) {
        view = TYPE_CATEGORY;
        return;
    }
    n = picker_count(pick_category);
    for (i = 0; i < n; ++i) {
        if (picker_type(pick_category, i) == t) {
            pick_model = i;
        }
    }
    view = TYPE_MODEL;
}
void fw_para_push(void)
{
    const FrostControlEffect *e = frost_control_find(editor.types[selected]);
#ifdef FROST_BOOT_SPLASH
    if (!boot_complete) {
        return;
    }
#endif
    uint32_t now = gp5_ms();
    if (now - last_para < 35u) {
        return;
    }
    last_para = now;
    last_input_ms = now;
    if (popup_kind) {
        /* a press closes CHAIN TOO BIG / DSP LIMIT too */
        popup_kind = 0;
        ++generation;
        return;
    }
    if (ir_file_client.state || preset_client.state || capture_client.state) {
        return;
    }
    if (view == TUNER) {
        tuner_ref_unlocked = !tuner_ref_unlocked;
        ++generation;
        return;
    }
    if (is_home_view(view)) {
        /* decided on release / after the hold time */
        para_down = 1;
        para_long = 0;
        para_down_ms = now;
        return;
    }
    if (view == SETTINGS || view == SETTINGS_VALUE || view == SETTINGS_CONFIRM) {
        settings_press();
        ++generation;
        return;
    }
    if (view == FROST_BOARD_CTL_LIST) {
        unsigned slot = board_ctl_slot(board_ctl_pos);
        if (slot >= FROST_SLOT_COUNT) {
            view = FROST_PEDALBOARD;
        } else if (editor_editable(&editor)) {
            ctl_sync();
            ctl_mask ^= 1u << slot;
            changed = 1;
        }
        ++generation;
        return;
    }
    if (view == CHAIN) {
        view = PARAMETERS;
        parameter = 0;
        param_head = 1;
    } else if (view == PRESETS) {
        if (preset_choice == FROST_PRESETS) {
            view = presets_from_home ? home_view() : PARAMETERS;
            presets_from_home = 0;
        } else if (preset_choice == PRESET_ROW_SAVE) {
            if (current_preset < FROST_PRESETS && fw_flash_save(current_preset)) {
                view = home_view();
            }
        } else {
            view = PRESET_CONFIRM;
            preset_action = 0;
        }
    } else if (view == PRESET_CONFIRM) {
        if (!preset_action) {
            view = PRESETS;
        } else if (preset_action == 1) {
            if (fw_flash_load(preset_choice)) {
                view = home_view();
                changed = 1;
            }
        } else if (preset_action == 4) {
            uint32_t r = store_color_record(preset_choice);
            if (board_mode() && r) {
                preset_color_pick = store_rec_color(FROST_FILE_AT(r));
                preset_color_crc = files_word(r + FROST_PST_BYTES - 4u);
                preset_color_notice = 0;
                view = FROST_PRESET_COLOR;
            }
        } else if (preset_action == 3) {
            name_open();
        } else if (fw_flash_save(preset_choice)) {
            view = home_view();
        }
    } else if (view == FROST_PRESET_COLOR) {
        if (!preset_color_save(preset_choice, preset_color_pick, preset_color_crc, now)) {
            preset_color_notice = "NOT SAVED - RETRY";
        } else {
            view = PRESETS;
        }
    } else if (view == PRESET_NAME) {
        name_press();
    } else if (view == NAM_LIST || view == IR_LIST) {
        unsigned kind = list_kind();
        char label[24];
        list_notice = 0;
        if (list_pos + 1u == list_total()) {
            view = PARAMETERS; /* BACK */
        } else if (!pick_row(kind, list_pos, label)) {
            list_notice = "EMPTY SLOT"; /* nothing stored there: refused */
        } else {
            if (kind) {
                ir_cabs[selected] = (uint16_t)list_pos;
                ir_file_client.held_cab[selected] = 64;
                ir_file_client.next_check = 0;
                changed = 1;
                if (kind == 2u && !list_pos) {
                    parameter = 0; /* its CAB row is gone */
                }
            } else if (editor_editable(&editor) &&
                       editor_queue_parameter(&editor, selected, 0, (int)list_pos)) {
                changed = 1;
            }
            view = PARAMETERS;
        }
    } else if (view == TYPE_CATEGORY) {
        if (pick_category == FROST_CATEGORIES) {
            view = PARAMETERS;
        } else {
            unsigned i;
            unsigned n = picker_count(pick_category);
            view = TYPE_MODEL;
            pick_model = 0;
            for (i = 0; i < n; ++i) {
                if (picker_type(pick_category, i) == editor.types[selected]) {
                    pick_model = i;
                }
            }
        }
    } else if (view == TYPE_MODEL) {
        if (pick_model == picker_count(pick_category)) {
            view = TYPE_CATEGORY;
        } else {
            if (editor_editable(&editor) &&
                picker_type(pick_category, pick_model) != editor.types[selected]) {
                uint8_t types[FROST_SLOT_COUNT];
                uint8_t order[FROST_SLOT_COUNT];
                unsigned i;
                for (i = 0; i < FROST_SLOT_COUNT; ++i) {
                    types[i] = editor.types[i];
                    order[i] = editor.order[i];
                }
                types[selected] = (uint8_t)picker_type(pick_category, pick_model);
                if (!one_cab(types)) {
                    popup_kind = 4;
                    popup_until = gp5_ms() + FROST_POPUP_MS;
                    ++generation;
                    view = PARAMETERS;
                    return;
                }
                if (editor_queue_route(&editor, types, order, editor.pre)) {
                    changed = 1;
                    arm_new_effect(selected, types[selected]);
                    /* a RAINSEL after an open SPLIT joins the two paths: DRY and WET start at 100,
                     * so both keep SPLIT's levels */
                    join_slot = types[selected] == FROST_RAINSEL &&
                                        chain_split_open(types, order, FROST_SLOT_COUNT, selected)
                                    ? selected + 1u
                                    : 0u;
                }
            }
            view = PARAMETERS;
        }
    } else if (view == PARAMETERS && param_head) {
        /* the title bar: pick another effect for this block */
        if (editor_editable(&editor)) {
            open_picker(); /* straight into the effects of the block's category */
        }
    } else if (view == PARAMETERS) {
        unsigned pk = 0;
        unsigned kind = row_kind(e, parameter, &pk);
        if (kind == ROW_BACK) {
            view = home_view();
        } else if (kind == ROW_TYPE && editor_editable(&editor)) {
            open_picker();
        } else if (kind == ROW_ACTIVE) {
            /* a press switches the block */
            if (editor_editable(&editor) &&
                editor_queue_enable(&editor, selected, !editor.desired_enabled[selected])) {
                changed = 1;
            }
        } else if (kind == ROW_CTL) {
            ctl_sync();
            choice = (ctl_mask >> selected) & 1u;
            view = VALUE;
        } else if (kind == ROW_CAB) {
            list_open(1u, ir_cabs[selected] <= FROST_IR_SLOTS ? ir_cabs[selected] : 0u);
        } else if (kind == ROW_PARAM && editor.types[selected] == FROST_NAM && pk == 0u) {
            if (editor_editable(&editor)) {
                int v = editor_integer(&editor, selected, 0);
                list_open(0u,
                          v < 0                               ? 0u
                          : (unsigned)v > FROST_CAPTURE_SLOTS ? FROST_CAPTURE_SLOTS
                                                              : (unsigned)v);
            }
        } else if (kind == ROW_PRESETS) {
            view = PRESETS;
            preset_choice = current_preset < FROST_PRESETS ? current_preset : 0u;
        } else if (kind == ROW_REMOVE) {
            /* asks first: CONFIRM? */
            if (editor_editable(&editor)) {
                view = VALUE;
            }
        } else if (editor_editable(&editor)) {
            choice = kind == ROW_TYPE ? editor.types[selected] : editor_position(selected);
            view = VALUE;
        }
    } else if (row_kind(e, parameter, 0) == ROW_CTL) {
        ctl_mask = (ctl_mask & ~(1u << selected)) | (choice << selected);
        changed = 1;
        view = PARAMETERS;
    } else if (row_kind(e, parameter, 0) == ROW_CAB) {
        ir_cabs[selected] = (uint16_t)choice;
        ir_file_client.held_cab[selected] = 64;
        ir_file_client.next_check = 0;
        changed = 1;
        view = PARAMETERS;
    } else {
        unsigned kind = row_kind(e, parameter, 0);
        if (editor_editable(&editor) && kind != ROW_PARAM && kind != ROW_ACTIVE) {
            uint8_t types[FROST_SLOT_COUNT];
            uint8_t order[FROST_SLOT_COUNT];
            unsigned i;
            unsigned pos = editor_position(selected);
            for (i = 0; i < FROST_SLOT_COUNT; ++i) {
                types[i] = editor.types[i];
                order[i] = editor.order[i];
            }
            if (kind == ROW_TYPE) {
                types[selected] = (uint8_t)choice;
            } else if (kind == ROW_REMOVE) {
                types[selected] = (uint8_t)FROST_EMPTY;
                parameter = 0;
            } else if (kind == ROW_POSITION) {
                if (choice > pos) {
                    for (i = pos; i < choice; ++i) {
                        order[i] = order[i + 1];
                    }
                    order[choice] = (uint8_t)selected;
                } else {
                    for (i = pos; i > choice; --i) {
                        order[i] = order[i - 1];
                    }
                    order[choice] = (uint8_t)selected;
                }
            }
            if (editor_queue_route(&editor, types, order, editor.pre)) {
                changed = 1;
            }
        }
        view = PARAMETERS;
    }
    ++generation;
}
static uint32_t knob_ms;
static int knob_dir;
static int knob_run; /* how fast PARA turns a value (acceleration) */
/* Crossing 1 kHz consumes a detent at the boundary itself, even for a
 * value set by a preset or the web editor between two knob steps. */
static int64_t peq_frequency_turn(int hz, int detents)
{
    const int boundary = FROST_PEQ_COARSE_START_HZ;
    if (hz < boundary && detents > 0) {
        const int to_boundary = (boundary - hz + 9) / 10;
        if (detents >= to_boundary) {
            return boundary + ((int64_t)detents - to_boundary) * 100;
        }
    } else if (hz > boundary && detents < 0) {
        const int to_boundary = (hz - boundary + 99) / 100;
        if (detents <= -to_boundary) {
            return boundary + ((int64_t)detents + to_boundary) * 10;
        }
    }
    const int step = hz > boundary || (hz == boundary && detents > 0) ? 100 : 10;
    return hz + (int64_t)detents * step;
}
void fw_para_turn(int detents)
{
    const FrostControlEffect *e = frost_control_find(editor.types[selected]);
#ifdef FROST_BOOT_SPLASH
    if (!boot_complete) {
        return;
    }
#endif
    if (!detents) {
        return;
    }
    last_input_ms = gp5_ms();
    /* 2026-12-08: a turn closes the CHAIN TOO BIG / DSP LIMIT screen and does nothing else (it used
     * to reach the value under it, which the DSP refused again, so the screen kept coming back). */
    if (popup_kind) {
        popup_kind = 0;
        ++generation;
        return;
    }
    if (view == SETTINGS || view == SETTINGS_VALUE || view == SETTINGS_CONFIRM) {
        settings_turn(detents);
        ++generation;
        return;
    }
    if (view == FROST_BOARD_CTL_LIST) {
        int n = (int)board_ctl_count();
        board_ctl_pos = (unsigned)(((int)board_ctl_pos + detents % n + n) % n);
        ++generation;
        return;
    }
    if (view == TUNER) {
        int r;
        if (!tuner_ref_unlocked) {
            return;
        }
        if (detents > 20) {
            r = 450;
        } else if (detents < -20) {
            r = 425;
        } else {
            r = (int)globals.tuner_ref + detents;
        }
        if (r < 425) {
            r = 425;
        } else if (r > 450) {
            r = 450;
        }
        globals.tuner_ref = (unsigned)r;
        tuner_ref_dirty = 1;
        tuner_client_update(&tuner_client, globals.tuner_ref);
        ++generation;
        return;
    }
    if (is_home_view(view)) {
        if (view == SETLIST_HOME && set_count) {
            setlist_pick(detents); /* the songs; a press goes to the blocks */
        } else {
            home_turn(detents);
        }
        ++generation;
        return;
    } else if (ir_file_client.state || preset_client.state || capture_client.state) {
        return;
    } else if (view == PRESETS) {
        int count = (int)PRESET_ROWS;
        preset_choice = preset_row_at(
            (unsigned)(((int)preset_row_pos(preset_choice) + detents % count + count) % count));
    } else if (view == PRESET_CONFIRM) {
        int count = preset_color_available() ? 5 : 4;
        preset_action = (unsigned)(((int)preset_action + detents % count + count) % count);
    } else if (view == FROST_PRESET_COLOR) {
        const int count = FROST_PRESET_COLORS;
        preset_color_notice = 0;
        preset_color_pick = (unsigned)(((int)preset_color_pick + detents % count + count) % count);
    } else if (view == PRESET_NAME) {
        name_notice = 0;
        name_pick = (unsigned)(((int)name_pick + detents % (int)NAME_ITEMS + (int)NAME_ITEMS) %
                               (int)NAME_ITEMS);
    } else if (view == NAM_LIST || view == IR_LIST) {
        int count = (int)list_total();
        list_notice = 0;
        list_pos = (unsigned)(((int)list_pos + detents % count + count) % count);
    } else if (view == TYPE_CATEGORY) {
        int k = detents < 0 ? -detents : detents;
        for (k %= FROST_CATEGORIES + 1; k > 0; --k) {
            pick_category = picker_near(pick_category, detents < 0 ? -1 : 1);
        }
    } else if (view == TYPE_MODEL) {
        int count = (int)picker_count(pick_category) + 1;
        pick_model = (unsigned)(((int)pick_model + detents % count + count) % count);
    } else if (view == PARAMETERS) { /* the title bar, then the rows, round again */
        int count = (int)row_total(e) + 1;
        int pos = param_head ? 0 : (int)parameter + 1;
        pos = (pos + detents % count + count) % count;
        param_head = pos == 0;
        if (pos) {
            parameter = (unsigned)(pos - 1);
        }
    } else if (row_kind(e, parameter, 0) == ROW_ACTIVE) {
        if (editor_queue_enable(&editor,
                                selected,
                                editor.desired_enabled[selected] ^ (unsigned)(detents % 2 != 0))) {
            changed = 1;
        }
    } else if (row_kind(e, parameter, 0) == ROW_CTL) {
        choice = (unsigned)(((int)choice + detents % 2 + 2) % 2);
    } else if (row_kind(e, parameter, 0) == ROW_REMOVE) {
        view = PARAMETERS; /* turning cancels the removal */
    } else if (row_kind(e, parameter, 0) == ROW_CAB) {
        choice = (unsigned)(((int)choice + detents % (int)(FROST_IR_SLOTS + 1u) +
                             (int)(FROST_IR_SLOTS + 1u)) %
                            (int)(FROST_IR_SLOTS + 1u));
    } else if (editor_editable(&editor)) {
        unsigned pk = 0;
        unsigned kind = row_kind(e, parameter, &pk);
        if (kind == ROW_PARAM) {
            const Parameter desc = editor_eq_parameter(e, pk);
            const Parameter *p = &desc;
            const unsigned peq_count = frost_peq_count(editor.types[selected]);
            int64_t cur = editor_integer(&editor, selected, pk);
            if (peq_count) {
                cur = frost_peq_control_value(
                    (unsigned)editor_integer(&editor, selected, 0u), pk, (int)cur, peq_count);
            }
            int64_t value = cur + (int64_t)detents * p->step;
            if (peq_count && pk % 3u == 2u) {
                value = peq_frequency_turn((int)cur, detents);
                knob_run = 0;
            } else {
                /* On the third quick report in the same direction, a control with
                 * at least 50 steps moves ten steps per detent and snaps to that grid. */
                uint32_t now = gp5_ms();
                int dir = detents > 0 ? 1 : -1;
                int k = detents > 0 ? detents : -detents;
                knob_run = now - knob_ms < 90u && dir == knob_dir ? knob_run + 1 : 1;
                knob_ms = now;
                knob_dir = dir;
                if (knob_run >= 3 && (p->maximum - p->minimum) / p->step >= 50) {
                    int64_t q = 10 * (int64_t)p->step;
                    /* f: cur rounded down to tens */
                    int64_t f = cur >= 0 ? cur / q : -((-cur + q - 1) / q);
                    if (dir > 0) {
                        value = (f + k) * q;
                    } else {
                        /* from cur rounded up to tens */
                        value = ((f * q == cur ? f : f + 1) - k) * q;
                    }
                }
            }
            if (value < p->minimum) {
                value = p->minimum;
            }
            if (value > p->maximum) {
                value = p->maximum;
            }
            if (editor_queue_parameter(&editor, selected, pk, (int)value)) {
                changed = 1;
            }
        } else if (kind == ROW_TYPE) {
            int index = choice == FROST_EMPTY ? FROST_EFFECTS : (int)choice;
            int count = FROST_EFFECTS + 1;
            index = (index + detents % count + count) % count;
            choice = index == FROST_EFFECTS ? FROST_EMPTY : (unsigned)index;
        } else {
            /* POSITION 1..N */
            int n = (int)FROST_SLOT_COUNT;
            choice = (unsigned)(((int)choice + detents % n + n) % n);
        }
    }
    ++generation;
}
int fw_draw(unsigned knob, int force)
{
    (void)knob;
#ifdef FROST_BOOT_SPLASH
    if (!boot_complete) {
        if (boot_band < 80) {
            gp5_blit(0, boot_band, 160, 8, frost_boot_pixels + boot_band * 160);
            boot_band += 8;
            return 1;
        }
        if (!boot_waiting) {
            boot_mark = gp5_ms();
            boot_waiting = 1;
        }
        if (gp5_ms() - boot_mark < 1500u) {
            return 1;
        }
        boot_complete = 1;
        force = 1;
    }
#endif
    {
        uint32_t now = gp5_ms();
#ifdef FROST_IR_LINK
        irl_poll(now);
#endif
        save_service(now);
#if FROST_SLOT_COUNT == 9u
        /* presets of Frost 0.1 and 0.2 */
        if (fw_editor_ready() && store_upgrade_tick(now)) {
            ++generation;
            return 1;
        }
#endif
#ifdef FROST_FACTORY_PRESETS
        if (!factory_checked && fw_editor_ready()) {
            if (factory_store_tick(now)) {
                ++generation;
                return 1;
            }
            factory_checked = 1;
        }
#endif
        foot_debounce(now);
        if (tap_mode && (int32_t)(now - tap_until) >= 0) {
            tap_mode = 0;
            ++generation;
        }
        if (para_down && !para_long && is_home_view(view) &&
            (uint32_t)(now - para_down_ms) >= FROST_LONG_PRESS_MS) {
            para_long = 1;
            settings_open();
            ++generation;
        }
        foot_hold_tick(now);
        if (view == CHAIN && globals.home != HOME_CHAIN && !para_down && !foot_down &&
            (uint32_t)(now - last_input_ms) >= FROST_HOME_RETURN_MS && editor_editable(&editor)) {
            view = home_view();
            ++generation;
        }
        /* The boot preset is written by last_preset_service once playing pauses. */
        {
            uint32_t old_crc = set_crc;
            uint32_t old_addr = set_addr;
            uint32_t old_epoch = set_epoch;
            unsigned old_count = set_count;
            setlist_refresh();
            if (old_crc != set_crc || old_count != set_count || old_addr != set_addr ||
                (old_epoch == UINT32_MAX) != (set_epoch == UINT32_MAX)) {
                ++generation;
            }
        }
        if (set_pending && !preset_client.state && !ir_file_client.state && editor.ready) {
            if (preset_client.error) {
                set_order = set_prev_order;
                set_part = set_prev_part;
                set_loaded = 0;
                set_error = 1;
            } else if (fw_editor_ready()) {
                set_loaded = 1;
                set_error = 0;
            }
            if (preset_client.error || fw_editor_ready()) {
                set_pending = 0;
                ++generation;
            }
        }
        /* a picked song is dropped when the card closes, but not for the tuner */
        if (set_picking && view != SETLIST_HOME && !(view == TUNER && tuner_home == SETLIST_HOME)) {
            setlist_unpick();
            ++generation;
        }
        if (view == SETLIST_HOME && set_count) {
            boot_load_done = 1;
        }
        if (view == SETLIST_HOME && !set_loaded && !set_pending && !set_error && set_count &&
            fw_editor_ready()) {
            (void)setlist_start(set_order, set_part);
        }
        if (!boot_load_done && fw_editor_ready()) {
            boot_load_done = 1;
            /* a preset of regular Frost with an FCM loses its amp here: start with the NAM and a
             * cabinet instead */
            if (store_preset_was_fcm(globals.last_preset)) {
                current_preset = 255;
                globals.last_preset = 255;
            }
            if (view == SETLIST_HOME && set_count) {
                (void)setlist_start(set_order, set_part);
                last_preset_dirty = 0;
            }
            /* until it is in, no preset is the current one: a refused load (DSP LIMIT) leaves the
               built-in chain, which a SAVE must not put in its place */
            else if (globals.last_preset < FROST_PRESETS && store_preset(globals.last_preset) &&
                     (current_preset = 255u, fw_flash_load(globals.last_preset))) {
                last_preset_dirty = 0;
                ++generation;
            }
#ifdef FROST_EMPTY_BOOT_CHAIN
            /* 2026-11-18 (user): without a saved preset to recall, start with an
             * empty chain (all six slots empty) instead of the built-in demo chain. */
            else {
                uint8_t types[FROST_SLOT_COUNT];
                uint8_t order[FROST_SLOT_COUNT];
                unsigned i;
                for (i = 0; i < FROST_SLOT_COUNT; ++i) {
                    unsigned type = FROST_EMPTY;
                    if (i == 0u) {
                        type = FROST_NAM;
                    } else if (i == 1u) {
                        type = FROST_IR;
                    }
                    types[i] = (uint8_t)type;
                    order[i] = (uint8_t)i;
                }
                if (editor_queue_route(&editor, types, order, editor.pre)) {
                    boot_nam_on = 1;
                    ++generation;
                }
            }
#endif
        }
        /* A new block starts off; the NAM and the cabinet of the starting chain are switched on
         * once they are there. */
        if (boot_nam_on && editor.types[0] == FROST_NAM && editor_editable(&editor) &&
            editor_queue_enable(&editor, 0, 1u) && editor_queue_enable(&editor, 1, 1u)) {
            boot_nam_on = 0;
            changed = 1;
            ++generation;
        }
        last_preset_service(now);
    }
#ifdef FROST_DSP_USAGE
    if (frost_dsp_usage_tick(&dsp_usage, gp5_ms())) {
        dsp_usage_dirty = 1;
    }
#endif
    popup_tick(gp5_ms());
    if (force || draw_generation != generation) {
        render();
        render_popup();
        draw_generation = generation;
        band = 0;
        if (force || view != band_view) {
            /* a new page: every band */
            band_view = view;
            band_full = 1u;
        }
#ifdef FROST_DSP_USAGE
        dsp_usage_dirty = 0;
        dsp_usage_band = 16;
#endif
    }
    if (band >= 80) {
#ifdef FROST_DSP_USAGE
        if (dsp_usage_dirty) {
            /* the load shows only on the preset LIST card */
            if (view == PRESET_HOME) {
                ++generation;
            }
            dsp_usage_dirty = 0;
        }
        if (view == CHAIN && dsp_usage_band < 16) {
            band_sent[dsp_usage_band >> 3] = band_hash(framebuffer + dsp_usage_band * 160);
            gp5_blit(0, dsp_usage_band, 160, 8, framebuffer + dsp_usage_band * 160);
            dsp_usage_band += 8;
            return dsp_usage_band < 16;
        }
#endif
        return 0;
    }
    /* The whole picture in one go (2026-12-24): a picture that is replaced halfway never stays half
     * drawn. With the NAM playing all ten bands take some 27 ms, so a band that did not change is
     * skipped. */
    while (band < 80) {
        const uint16_t *b = framebuffer + band * 160;
        const uint32_t h = band_hash(b);
        const unsigned k = band >> 3;
        if (band_full || h != band_sent[k]) {
            band_sent[k] = h;
            gp5_blit(0, band, 160, 8, b);
        }
        band += 8;
    }
    band_full = 0;
    return 0;
}
