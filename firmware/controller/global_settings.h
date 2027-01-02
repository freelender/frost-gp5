#ifndef FROST_GLOBAL_SETTINGS_H
#define FROST_GLOBAL_SETTINGS_H
/* Stage 2b global settings (docs/User%20Guide.md): one 64-byte record in
 * the group file glb-0 (firmware FGLB) on controller flash area A, written
 * copy-on-write like presets (preset_store.h). Input gain, cabinet override and
 * output mode go to the DSP (firmware/protocol/global_wire.h) through a small
 * reconcile client; output level scales the volume knob's level; brightness
 * drives the backlight. Main-loop code only. */
#include "preset_store.h"
#ifdef FROST_BT_OWN
#include "bt_keys.h"
#endif
#include "firmware/protocol/global_wire.h"
#include "firmware/protocol/analog_wire.h"
#include "firmware/version.h"
#ifdef FROST_USB_AUDIO
#include "usb_audio.h"
#include "bt/ble.h"
#endif
#define FROST_FIRMWARE_TEXT FROST_VERSION_DISPLAY
#define FROST_GLB_FIRM 0x424c4746u /* "FGLB" */
#define FROST_GLB_BYTES 64u
/* HOME: CHAIN or STOMP (2026-12-05). PRESET and SETLIST are kept only to read older records: they
 * are now the LIST screen (globals.list_mode), a stop before block 1 in both homes. */
enum { HOME_CHAIN, HOME_PRESET, HOME_STOMP, HOME_SETLIST, FROST_HOME_PEDALBOARD, HOMES };
enum { LIST_PRESETS, LIST_SETLIST, LISTS };
enum {
    LOOP_SONG,
    LOOP_SETLIST,
    LOOPS
}; /* DISPLAY -> LOOP: after a song's last part, its first part or the next song */
enum { HOLD_TUNER, HOLD_BACK, HOLD_SONG, HOLDS };
#define FROST_GLOBAL_GROUP_BYTES FROST_GROUP_DATA
/* Setlists share the unused tail of glb-0. No extra storage sector. */
static uint32_t globals_record(void)
{
    uint32_t d = store_group(FROST_GLB_FIRM, "glb-0", FROST_GLOBAL_GROUP_BYTES);
    return d ? d : store_group(FROST_GLB_FIRM, "glb-0", FROST_GLB_BYTES);
}
enum {
    FOOT_BLOCK,
    FOOT_CTL,
    FOOT_AB,
    FROST_FOOT_BYPASS,
    FROST_FOOT_MODES
}; /* FOOTSWITCH -> FOOTSW: what a tap does on the CHAIN home */
typedef struct {
    FrostGlobalEqBand eq[3];
    unsigned eq_enabled;
    int in_gain_db;     /* -20..+20 */
    unsigned out_level; /* 0..100 % */
    unsigned out_mode; /* 0 mono, 1 stereo, 2 balanced (mono signal inverted on the right output) */
    unsigned cab_override;  /* 0 off, 1 on: every IR block bypassed */
    unsigned brightness;    /* 0..100 %, steps of 10 */
    unsigned home;          /* HOME_* */
    unsigned last_preset;   /* 0..59, 255 = none */
    unsigned tuner_ref;     /* tuner reference A4, 425..450 Hz */
    unsigned foot_hold;     /* FOOTSWITCH -> HOLD, a footswitch hold on any home screen: HOLD_TUNER,
                               HOLD_BACK (previous preset / song part), HOLD_SONG (next song; the tuner
                               when LIST is PRESETS) */
    unsigned set_loop;      /* LOOP_SONG (default) or LOOP_SETLIST */
    unsigned factory_state; /* 0 fresh, 1 initialized/skipped, 2 seeding */
    unsigned tap_note;      /* 32t: 0 quarter, 1 dotted eighth, 2 eighth */
    unsigned tempo_light;   /* 32t: 1 = footswitch LED flashes the tempo */
    unsigned
        tap_tempo; /* 32u: 1 = footswitch hold on a tempo effect taps; 0 (default) = as before */
    unsigned footswitch_ctl; /* FOOT_BLOCK (default) the selected block, FOOT_CTL the preset's CTL
                                group, FOOT_AB the last two presets */
    unsigned tap_target; /* 0 (default) = a tap sets the selected effect, 1 = every tempo effect in
                            the chain */
    unsigned direct_monitor; /* 1 (default) = hear the chain alongside USB playback */
    unsigned usb_rec; /* USB recording: 0 (default) = the stereo output, 1 = WET+DRY (left effects,
                         right dry guitar) */
    unsigned bluetooth; /* 1 (default) = BLE MIDI enabled */
    unsigned led_on; /* footswitch LED colour of an effect that is on: FROST_LED_ON_* (0 = mint, as
                        before) */
    unsigned
        led_off; /* ... and of an effect that is off: FROST_LED_OFF_* (0 = dim red, as before) */
    unsigned chain_size; /* DISPLAY -> SIGNAL CHAIN: 0 small, 1 medium (default, the 2x3 grid), 2
                            large */
    unsigned list_mode;  /* DISPLAY -> LIST: LIST_PRESETS (default) or LIST_SETLIST, the screen
                            before block 1 */
    unsigned
        ab_preset; /* FOOTSWITCH = A/B: the other preset of the pair, as last written, 255 = none */
    unsigned bass_input; /* AUDIO -> INSTRUMENT: the INSTR a newly added effect starts with, 0 GTR
                            (default), 1 BASS (slot_editor.h arm_new_effect) */
    unsigned analog_bypass; /* 0 DSP (default), 1 TRUE, mono only */
    unsigned artwork_off;   /* 0 (including legacy records) shows art, 1 text only */
} FrostGlobals;
/* FOOTSWITCH -> LED ON / LED OFF choices (slot_editor.h led_colour). EFFECT follows the selected
 * effect's category colour. */
enum {
    FROST_LED_ON_MINT,
    FROST_LED_ON_GREEN,
    FROST_LED_ON_BLUE,
    FROST_LED_ON_ICE,
    FROST_LED_ON_PURPLE,
    FROST_LED_ON_PINK,
    FROST_LED_ON_RED,
    FROST_LED_ON_ORANGE,
    FROST_LED_ON_YELLOW,
    FROST_LED_ON_WHITE,
    FROST_LED_ON_EFFECT,
    FROST_LED_ON_CHOICES
};
enum {
    FROST_LED_OFF_DIM_RED,
    FROST_LED_OFF_DARK,
    FROST_LED_OFF_DIM_BLUE,
    FROST_LED_OFF_DIM_WHITE,
    FROST_LED_OFF_DIM_EFFECT,
    FROST_LED_OFF_CHOICES
};
static FrostGlobals globals;
/* Performance controls are volatile: MIDI never saves global preferences. */
static unsigned midi_bypass;
static unsigned board_auto_bypass;
static unsigned bypass_requested(void)
{
    return midi_bypass || board_auto_bypass;
}
/* MIDI CC 92/93/94 override the saved tap tempo settings until restart or
 * until that setting is edited in GLOBAL SETTINGS (255 = no override). */
static unsigned midi_tap_tempo = 255u;
static unsigned midi_tap_note = 255u;
static unsigned midi_tap_target = 255u;
static unsigned tap_tempo_on(void)
{
    return midi_tap_tempo <= 1u ? midi_tap_tempo : globals.tap_tempo;
}
static unsigned tap_note_now(void)
{
    return midi_tap_note <= 2u ? midi_tap_note : globals.tap_note;
}
static unsigned tap_target_now(void)
{
    return midi_tap_target <= 1u ? midi_tap_target : globals.tap_target;
}
static unsigned global_output_flags(void)
{
    unsigned mode = globals.out_mode == 2u ? FROST_GLOBAL_BALANCED : (globals.out_mode & 1u);
    return mode | (globals.usb_rec ? FROST_GLOBAL_USB_DRY : 0u) |
           (bypass_requested() ? FROST_GLOBAL_BYPASS : 0u);
}
void gp5_backlight_duty(unsigned percent);
static void globals_defaults(FrostGlobals *g)
{
    for (unsigned i = 0; i < 3u; ++i) {
        g->eq[i] = frost_global_eq_default(i);
    }
    g->eq_enabled = 0;
    g->in_gain_db = 0;
    g->out_level = 100;
    g->out_mode = 0;
    g->cab_override = 0;
    g->brightness = 100;
    g->home = HOME_CHAIN;
    g->usb_rec = 0;
    g->last_preset = 255;
    g->tuner_ref = 440;
    g->foot_hold = HOLD_TUNER;
    g->set_loop = LOOP_SONG;
    g->factory_state = 0;
    g->tap_note = 0;
    g->tempo_light = 1;
    g->tap_tempo = 0;
    g->tap_target = 0;
    g->footswitch_ctl = 0;
    g->direct_monitor = 1;
    g->bluetooth = 1;
    g->led_on = FROST_LED_ON_EFFECT;
    g->led_off = FROST_LED_OFF_DARK;
    g->chain_size = 1u;
    g->list_mode = LIST_PRESETS;
    g->ab_preset = 255;
    g->bass_input = 0;
    g->analog_bypass = 0;
    g->artwork_off = 0;
}
static int globals_valid(const FrostGlobals *g)
{
    return g->in_gain_db >= -20 && g->in_gain_db <= 20 && g->out_level <= 100 && g->out_mode <= 2 &&
           g->usb_rec <= 1u && g->cab_override <= 1 && g->brightness <= 100 &&
           g->brightness % 10u == 0 && g->home < HOMES && g->foot_hold < HOLDS &&
           g->set_loop < LOOPS && (g->last_preset < FROST_PRESETS || g->last_preset == 255) &&
           g->tuner_ref >= 425u && g->tuner_ref <= 450u && g->tap_note <= 2u &&
           g->tempo_light <= 1u && g->tap_tempo <= 1u && g->tap_target <= 1u &&
           g->footswitch_ctl < FROST_FOOT_MODES && g->direct_monitor <= 1u && g->bluetooth <= 1u &&
           g->led_on < FROST_LED_ON_CHOICES && g->led_off < FROST_LED_OFF_CHOICES &&
           g->chain_size <= 2u && g->list_mode < LISTS &&
           (g->ab_preset < FROST_PRESETS || g->ab_preset == 255) && g->bass_input <= 1u &&
           g->analog_bypass <= 1u && g->artwork_off <= 1u;
}
/* record: 'FG' 1 0 | in_gain(i8) out_level out_mode cab brightness home last_preset 0 | ... |
 * led_on+1 @24 led_off+1 @25 chain_size+1 @26 list_mode+1 @27 usb_rec+1 @28 A/B @29 A/B pair+1 @30
 * instrument+1 @31 loop+1 @32 hold=song @33 | 0... | crc32 @60 */
/* the record holds INSTRUMENT (byte 31): an older one needs a save even when the choice is the
 * same */
static unsigned globals_instrument_kept;
/* 50–51: independent extension record for bypass/board/artwork. The old
 * experimental image used 34–37; recognise that layout only if every
 * remaining EQ byte is zero and all four old flags are Boolean. */
#define FROST_GLB_BOARD_TAG 0xb1u
static unsigned globals_board_flags(uint32_t d)
{
    const volatile uint8_t *r = FROST_FILE_AT(d);
    if (r[50] == FROST_GLB_BOARD_TAG) {
        return r[51] & 15u;
    }
    for (unsigned i = 34u; i < 38u; ++i) {
        if (r[i] > 1u) {
            return 0u;
        }
    }
    for (unsigned i = 38u; i < 60u; ++i) {
        if (r[i]) {
            return 0u;
        }
    }
    return (unsigned)r[34] | ((unsigned)r[35] << 1) | ((unsigned)r[36] << 2) |
           ((unsigned)r[37] << 3);
}
static unsigned globals_legacy_board_record(uint32_t d)
{
    const volatile uint8_t *r = FROST_FILE_AT(d);
    if (r[50] == FROST_GLB_BOARD_TAG) {
        return 0u;
    }
    for (unsigned i = 34u; i < 38u; ++i) {
        if (r[i] > 1u) {
            return 0u;
        }
    }
    for (unsigned i = 38u; i < 60u; ++i) {
        if (r[i]) {
            return 0u;
        }
    }
    return 1u;
}
static void globals_read(void)
{
    char name[8];
    uint32_t d;
    FrostGlobals g;
    globals_defaults(&globals);
    globals_instrument_kept = 0;
    store_group_name(name, 'g', 'l', 'b', 0);
    d = globals_record();
    if (!d) {
        return;
    }
    if (FROST_FILE_AT(d)[0] != 0x46 || FROST_FILE_AT(d)[1] != 0x47 || FROST_FILE_AT(d)[2] != 1u ||
        files_crc(d, 60) != files_word(d + 60)) {
        return;
    }
    const unsigned board_flags = globals_board_flags(d);
    g.in_gain_db = (int)(int8_t)FROST_FILE_AT(d)[4];
    g.out_level = FROST_FILE_AT(d)[5];
    g.out_mode = FROST_FILE_AT(d)[6];
    g.cab_override = FROST_FILE_AT(d)[7];
    g.brightness = FROST_FILE_AT(d)[8];
    g.home = (board_flags & 4u) ? FROST_HOME_PEDALBOARD : FROST_FILE_AT(d)[9];
    g.last_preset = FROST_FILE_AT(d)[10];
    /* 0 (a 31v record) = 440 */
    g.tuner_ref = FROST_FILE_AT(d)[11] ? 400u + FROST_FILE_AT(d)[11] : 440u;
    /* byte 12 was SETLIST HOLD: 1 TUNER, 2 PREV PART (now BACK); 0 = tuner */
    g.foot_hold = FROST_FILE_AT(d)[12] ? FROST_FILE_AT(d)[12] - 1u : 0u;
    if (FROST_FILE_AT(d)[33] == 1u) {
        g.foot_hold = HOLD_SONG; /* its own byte: an earlier firmware reads TUNER */
    }
    /* older record = song */
    g.set_loop = FROST_FILE_AT(d)[32] ? FROST_FILE_AT(d)[32] - 1u : LOOP_SONG;
    g.factory_state = FROST_FILE_AT(d)[13] <= 2u ? FROST_FILE_AT(d)[13] : 1u;
    /* Bytes 34–49 extend the old record. Keep the original gain bytes readable. */
    const unsigned eq_record = globals_legacy_board_record(d) ? 0u : FROST_FILE_AT(d)[34];
    g.eq_enabled = eq_record == 2u;
    for (unsigned i = 0; i < 3u; ++i) {
        const int db = (int8_t)FROST_FILE_AT(d)[14u + i];
        g.eq[i] = frost_global_eq_default(i);
        if (eq_record == 1u || eq_record == 2u) {
            FrostGlobalEqBand band;
            const int gain = (int8_t)FROST_FILE_AT(d)[47u + i];
            if (frost_global_eq_unpack(files_word(d + 35u + 4u * i), &band) &&
                frost_global_eq_gain_valid(gain)) {
                band.gain_ddb = (int8_t)gain;
                g.eq[i] = band;
                continue;
            }
        }
        if (db >= FROST_GLOBAL_EQ_MIN && db <= FROST_GLOBAL_EQ_MAX) {
            g.eq[i].gain_ddb = (int8_t)(db * 10);
            if (!eq_record && db) {
                g.eq_enabled = 1;
            }
        }
    }
    /* 32t; 0 (older record) = quarter */
    g.tap_note = FROST_FILE_AT(d)[17] ? FROST_FILE_AT(d)[17] - 1u : 0u;
    /* 32t; 0 (older record) = on */
    g.tempo_light = FROST_FILE_AT(d)[18] ? FROST_FILE_AT(d)[18] - 1u : 1u;
    /* 32u; 0 (older record) = off */
    g.tap_tempo = FROST_FILE_AT(d)[19] ? FROST_FILE_AT(d)[19] - 1u : 0u;
    /* 0 (older record) = selected */
    g.tap_target = FROST_FILE_AT(d)[20] ? FROST_FILE_AT(d)[20] - 1u : 0u;
    /* A/B has its own byte: an earlier firmware reads BLOCK */
    if (board_flags & 2u) {
        g.footswitch_ctl = FROST_FOOT_BYPASS;
    } else {
        g.footswitch_ctl = FROST_FILE_AT(d)[29] == 1u ? FOOT_AB : FROST_FILE_AT(d)[21];
    }
    /* older record = on */
    g.direct_monitor = FROST_FILE_AT(d)[22] ? FROST_FILE_AT(d)[22] - 1u : 1u;
    g.bluetooth = FROST_FILE_AT(d)[23] ? FROST_FILE_AT(d)[23] - 1u : 1u; /* older record = on */
    /* older record = mint */
    g.led_on = FROST_FILE_AT(d)[24] ? FROST_FILE_AT(d)[24] - 1u : FROST_LED_ON_MINT;
    /* older record = dim red */
    g.led_off = FROST_FILE_AT(d)[25] ? FROST_FILE_AT(d)[25] - 1u : FROST_LED_OFF_DIM_RED;
    /* older record = medium */
    g.chain_size = FROST_FILE_AT(d)[26] ? FROST_FILE_AT(d)[26] - 1u : 1u;
    g.list_mode = FROST_FILE_AT(d)[27]     ? FROST_FILE_AT(d)[27] - 1u
                  : g.home == HOME_SETLIST ? LIST_SETLIST
                                           : LIST_PRESETS;
    g.usb_rec = FROST_FILE_AT(d)[28] ? FROST_FILE_AT(d)[28] - 1u : 0u; /* older record = stereo */
    /* older record = none yet */
    g.ab_preset = FROST_FILE_AT(d)[30] ? FROST_FILE_AT(d)[30] - 1u : 255u;
    g.analog_bypass = board_flags & 1u;
    g.artwork_off = (board_flags >> 3) & 1u;                              /* legacy zero = ON */
    g.bass_input = FROST_FILE_AT(d)[31] ? FROST_FILE_AT(d)[31] - 1u : 0u; /* older record = GTR */
    /* older homes: the chain with that LIST */
    if (g.home == HOME_PRESET || g.home == HOME_SETLIST) {
        g.list_mode = g.home == HOME_SETLIST ? LIST_SETLIST : LIST_PRESETS;
        g.home = HOME_CHAIN;
    }
    if (globals_valid(&g)) {
        globals = g;
        globals_instrument_kept = FROST_FILE_AT(d)[31] != 0u;
    }
}
static unsigned globals_kept_rec;
static unsigned globals_due;
static uint32_t globals_next; /* a save waits for the background writer, not before globals_next */
static void globals_load(void)
{ /* recording is mono here: the choice stays in the record as it was */
    globals_read();
    globals_kept_rec = globals.usb_rec;
    globals.usb_rec = 0;
    globals_due = 0;
}
/* 1 = written (or nothing to do). */
static int globals_save(uint32_t now)
{
    (void)now;
    globals_due = 1;
    return 1; /* written by globals_service */
}
/* Merge live Global EQ moves into one write when the user stops editing. */
static void globals_defer_eq_save(uint32_t now)
{
    const uint32_t due = now + 1500u;
    globals_due = 1;
    if ((int32_t)(due - globals_next) > 0) {
        globals_next = due;
    }
}
static int globals_write(uint32_t now)
{
    if (store_job.step) {
        return 0;
    }
    char name[8];
    unsigned i;
    unsigned bytes = FROST_GLB_BYTES;
    uint32_t old;
    if (files_host_written && (uint32_t)(now - files_host_write_ms) < FROST_STORE_GUARD_MS) {
        return 0;
    }
    old = store_group(FROST_GLB_FIRM, "glb-0", FROST_GLOBAL_GROUP_BYTES);
    if (old) {
        bytes = FROST_GLOBAL_GROUP_BYTES;
        for (i = 64u; i < bytes; ++i) {
            store_buf[i] = FROST_FILE_AT(old)[i];
        }
    }
    for (i = 0; i < FROST_GLB_BYTES; ++i) {
        store_buf[i] = 0;
    }
    store_buf[0] = 0x46;
    store_buf[1] = 0x47;
    store_buf[2] = 1;
    store_buf[4] = (uint8_t)(int8_t)globals.in_gain_db;
    store_buf[5] = (uint8_t)globals.out_level;
    store_buf[6] = (uint8_t)globals.out_mode;
    store_buf[7] = (uint8_t)globals.cab_override;
    store_buf[8] = (uint8_t)globals.brightness;
    store_buf[9] = (uint8_t)(globals.home == FROST_HOME_PEDALBOARD ? HOME_CHAIN : globals.home);
    store_buf[10] = (uint8_t)globals.last_preset;
    store_buf[11] = (uint8_t)(globals.tuner_ref - 400u);
    store_buf[12] = globals.foot_hold == HOLD_BACK ? 2u : 1u;
    store_buf[33] = globals.foot_hold == HOLD_SONG;
    store_buf[32] = (uint8_t)(globals.set_loop + 1u);
    store_buf[13] = (uint8_t)globals.factory_state;
    store_buf[34] = globals.eq_enabled ? 2u : 1u;
    for (i = 0; i < 3u; ++i) {
        store_buf[14u + i] = globals.eq_enabled ? (uint8_t)(globals.eq[i].gain_ddb / 10) : 0u;
        store_buf[47u + i] = (uint8_t)globals.eq[i].gain_ddb;
        frost_wire_put32(store_buf + 35u + 4u * i, frost_global_eq_pack(globals.eq[i]));
    }
    store_buf[17] = (uint8_t)(globals.tap_note + 1u);
    store_buf[18] = (uint8_t)(globals.tempo_light + 1u);
    store_buf[19] = (uint8_t)(globals.tap_tempo + 1u);
    store_buf[20] = (uint8_t)(globals.tap_target + 1u);
    store_buf[21] = globals.footswitch_ctl == FOOT_CTL;
    store_buf[29] = globals.footswitch_ctl == FOOT_AB;
    store_buf[22] = (uint8_t)(globals.direct_monitor + 1u);
    store_buf[23] = (uint8_t)(globals.bluetooth + 1u);
    store_buf[24] = (uint8_t)(globals.led_on + 1u);
    store_buf[25] = (uint8_t)(globals.led_off + 1u);
    store_buf[26] = (uint8_t)(globals.chain_size + 1u);
    store_buf[27] = (uint8_t)(globals.list_mode + 1u);
    store_buf[28] = (uint8_t)(globals.usb_rec + 1u);
    store_buf[30] = globals.ab_preset < FROST_PRESETS ? (uint8_t)(globals.ab_preset + 1u) : 0u;
    store_buf[31] = (uint8_t)(globals.bass_input + 1u);
    store_buf[28] = (uint8_t)(globals_kept_rec + 1u);
    store_buf[50] = FROST_GLB_BOARD_TAG;
    store_buf[51] = (uint8_t)((globals.analog_bypass != 0u) |
                              ((globals.footswitch_ctl == FROST_FOOT_BYPASS) << 1) |
                              ((globals.home == FROST_HOME_PEDALBOARD) << 2) |
                              ((globals.artwork_off != 0u) << 3));
    frost_wire_put32(store_buf + 60, store_crc_ram(store_buf, 60));
    {
        uint32_t d = globals_record();
        for (i = 0; d && i < FROST_GLB_BYTES && FROST_FILE_AT(d)[i] == store_buf[i]; ++i) {
        }
        if (d && i == FROST_GLB_BYTES) {
            return 1; /* nothing new */
        }
    }
    store_group_name(name, 'g', 'l', 'b', 0);
    if (!store_write_group(FROST_GLB_FIRM, name, bytes)) {
        return 0;
    }
    globals_instrument_kept = 1;
    return 1;
}
/* 0 % keeps a faint backlight (1 %) so the screen can still be read in the dark. */
static void globals_apply_backlight(void)
{
    gp5_backlight_duty(globals.brightness ? globals.brightness : 1u);
}
/* Host commands may temporarily override this saved preference. */
static unsigned direct_monitor_now(void)
{
#ifdef FROST_USB_AUDIO
    return (unsigned)gp5_usb_audio_direct();
#else
    return globals.direct_monitor;
#endif
}
static void globals_apply_direct_monitor(void)
{
#ifdef FROST_USB_AUDIO
    gp5_usb_audio_set_direct((int)globals.direct_monitor);
#endif
}
static void globals_apply_bluetooth(void)
{
#ifdef FROST_USB_AUDIO
    gp5_bt_set_enabled((int)globals.bluetooth);
#endif
#ifdef FROST_BT_OWN
    bt_classic_set(globals.bluetooth, gp5_ms());
#endif
}
static inline unsigned globals_level(unsigned knob_level)
{
    return knob_level * globals.out_level / 100u;
}
#define FROST_GLOBALS_RETRY_MS 5000u
static void globals_service(uint32_t now)
{
    if (store_job_failed == FROST_GLB_FIRM) {
        store_job_failed = 0;
        globals_due = 1;
        globals_next = now + FROST_GLOBALS_RETRY_MS;
    }
    if (!globals_due || store_job.step || (int32_t)(now - globals_next) < 0) {
        return;
    }
    globals_due = 0;
    if (!globals_write(now)) {
        globals_due = 1;
        globals_next = now + FROST_GLOBALS_RETRY_MS;
    }
}
/* Factory reset: erase the whole storage area (presets, IRs, settings) and the NAM files in one go,
 * which takes seconds. The platform's LED code turns the footswitch red until a restart when the
 * main loop is silent for a second (led.c), so it hears from here after every piece. */
unsigned fw_active(void);
void led_set_effect(uint32_t on);
static void globals_erase_screen(unsigned done, unsigned total); /* slot_editor.h */
static unsigned globals_used(uint32_t from, uint32_t to)
{
    unsigned n = 0;
    for (; from < to; from += FROST_FILES_SECTOR) {
        led_set_effect(fw_active());
        n += !flash_sector_blank(from);
    }
    return n;
}
static void globals_erase_used(uint32_t from, uint32_t to, unsigned *done, unsigned total)
{
    for (; from < to; from += FROST_FILES_SECTOR) {
        led_set_effect(fw_active());
        if (flash_sector_blank(from)) {
            continue;
        }
        (void)gp5_flash_erase_begin(from, FROST_STORE_SLICE_US);
        do {
            led_set_effect(fw_active());
        } while (gp5_flash_service(FROST_STORE_SLICE_US));
        globals_erase_screen(++*done, total);
    }
}
static void globals_factory_erase(void)
{
    unsigned done = 0;
    unsigned total;
    globals_erase_screen(0, 1);
    while (store_job.step) {
        store_job_tick();
        led_set_effect(fw_active());
    }
    store_job_failed = 0;
    total = globals_used(FROST_FILES_BASE, FROST_FILES_END) +
            globals_used(FROST_CAPTURES_BASE, FROST_CAPTURES_END);
    globals_erase_used(FROST_FILES_BASE, FROST_FILES_END, &done, total);
    globals_erase_used(FROST_CAPTURES_BASE, FROST_CAPTURES_END, &done, total);
    frost_store_scan();
    gp5_uart0_rx_err_clear();
    gp5_uart0_rx_int_clear();
    ++files_epoch;
    globals_defaults(&globals);
    globals_instrument_kept = 0;
#ifdef FROST_BT_OWN
    bt_keys_forget();
#endif
    globals_kept_rec = 0; /* and the factory presets come again (factory_store.h) */
}

/* ---- DSP sync (reconcile, like fcm_client.h) ---- */
enum { GLB_IDLE, GLB_SENT };
typedef struct {
    unsigned state;
    unsigned awaiting;
    unsigned known;
    unsigned retries;
    unsigned eq_known;
    unsigned eq_refused;
    unsigned eq_version;
    uint32_t dsp_eq[3];
    uint32_t dsp_eq_gains;
    int dsp_gain_ddb;
    unsigned dsp_cab;
    unsigned dsp_mode;
    uint32_t next_check;
    uint8_t saved[FROST_GLOBAL_REQUEST_BYTES];
    unsigned ana_known;
    unsigned ana_pref;
    unsigned ana_applied;
    unsigned ana_failed;
    unsigned ana_attempted;
    unsigned ana_supported;
    unsigned ana_unsupported;
    uint32_t ana_time;
    uint32_t ana_next;
    /* Route acknowledgement is separate from the confirmed preference used
     * by automatic bypass. An in-flight poll cannot confirm a later intent. */
    unsigned ana_route_valid;
    unsigned ana_request_current;
} FrostGlobalClient;
static void global_client_init(FrostGlobalClient *c, uint32_t now)
{
    c->eq_refused = 0;
    c->eq_known = 0;
    c->eq_version = FROST_GLOBAL_EQ_VERSION;
    c->dsp_eq_gains = 0;
    c->dsp_eq[2] = 0;
    c->dsp_eq[1] = 0;
    c->dsp_eq[0] = 0;
    c->retries = 0;
    c->known = 0;
    c->awaiting = 0;
    c->state = 0;
    c->dsp_gain_ddb = 0;
    c->dsp_mode = 0;
    c->dsp_cab = 0;
    c->next_check = now;
    c->ana_unsupported = 0;
    c->ana_supported = 0;
    c->ana_attempted = 0;
    c->ana_failed = 0;
    c->ana_applied = 0;
    c->ana_pref = 0;
    c->ana_known = 0;
    c->ana_next = now;
    c->ana_time = now;
    c->ana_route_valid = 0u;
    c->ana_request_current = 0u;
}
static void global_ana_invalidate_route(FrostGlobalClient *c, uint32_t now)
{
    c->ana_route_valid = 0u;
    c->ana_request_current = 0u;
    c->ana_next = now;
}
static int global_client_base_wanted(const FrostGlobalClient *c)
{
    return !c->known || c->dsp_gain_ddb != globals.in_gain_db * 10 ||
           c->dsp_cab != globals.cab_override || c->dsp_mode != global_output_flags();
}
/* Glide to unity when disabled. Keep the actual gains in the settings record. */
static uint32_t global_eq_dsp_word(unsigned band)
{
    FrostGlobalEqBand b = globals.eq[band];
    if (!globals.eq_enabled) {
        b.gain_ddb = 0;
    }
    return frost_global_eq_pack(b);
}
static uint32_t global_eq_dsp_gains(void)
{
    uint32_t gains = 0;
    if (globals.eq_enabled) {
        for (unsigned i = 0; i < 3u; ++i) {
            gains |= (uint32_t)(uint8_t)globals.eq[i].gain_ddb << (8u * i);
        }
    }
    return gains;
}
/* A valid older-DSP response permits only the old fixed three-band EQ.
 * Never send a packed v3 word to a v1-only DSP, and never keep a mismatched
 * v3 request in flight (that would starve analog preference reconciliation).
 * Preserve settings, but use the legacy whole-dB projection for v1. */
static uint32_t global_eq_legacy_word(unsigned band)
{
    return globals.eq_enabled ? (uint32_t)(int32_t)(globals.eq[band].gain_ddb / 10) : 0u;
}
static uint32_t global_eq_client_word(const FrostGlobalClient *c, unsigned band)
{
    return c->eq_version == 1u ? global_eq_legacy_word(band) : global_eq_dsp_word(band);
}
static int global_client_wanted(const FrostGlobalClient *c)
{
    if (global_client_base_wanted(c) || !c->eq_known ||
        (c->eq_version == FROST_GLOBAL_EQ_VERSION && c->dsp_eq_gains != global_eq_dsp_gains())) {
        return 1;
    }
    for (unsigned i = 0; i < 3u; ++i) {
        if (c->dsp_eq[i] != global_eq_client_word(c, i)) {
            return 1;
        }
    }
    return 0;
}
/* Best-effort side protocol: unsupported older DSP never prevents editing.
 * A stale status never lights the analog indicator. Poll only when necessary. */
static int global_ana_due(const FrostGlobalClient *c, uint32_t now)
{
    if ((int32_t)(now - c->ana_next) < 0) {
        return 0;
    }
    /* An explicit legacy ACK is terminal for this preference, but a lost
     * reply is not proof of unsupported hardware. Retry after the existing
     * backoff while bypass is requested or a known extension may retain
     * an applied route. Do not endlessly probe an idle unknown legacy DSP. */
    if (c->ana_failed && c->ana_attempted == globals.analog_bypass &&
        (c->ana_unsupported || (!bypass_requested() && !c->ana_supported))) {
        return 0;
    }
    return !c->ana_known || c->ana_pref != globals.analog_bypass ||
           (bypass_requested() && (globals.analog_bypass || !c->ana_route_valid)) || c->ana_applied;
}
/* Discovery or a preference update while the normal DSP path is active
 * is background work: do not take the next slot from a queued parameter,
 * enable, expression or route transaction. Once bypass is requested or
 * the analog path might still be applied, reconciliation is time-sensitive. */
static int global_ana_urgent(const FrostGlobalClient *c, uint32_t now)
{
    return global_ana_due(c, now) && (bypass_requested() || c->ana_applied);
}
static void global_ana_failed(FrostGlobalClient *c, uint32_t now)
{
    c->ana_applied = 0;
    c->ana_known = 0;
    c->ana_route_valid = 0u;
    c->ana_request_current = 0u;
    c->ana_failed = 1;
    c->ana_next = now + 1000u;
    c->state = GLB_IDLE;
    c->awaiting = 0;
}
static unsigned global_ana_led(const FrostGlobalClient *c, uint32_t now)
{
    return globals.analog_bypass && bypass_requested() && !globals.out_mode && !globals.usb_rec &&
           c->known && c->dsp_mode == global_output_flags() && c->ana_route_valid && c->ana_known &&
           c->ana_pref == 1u && c->ana_applied == 1u &&
           (uint32_t)(now - c->ana_time) < FROST_ANALOG_STALE_MS;
}
static int global_client_due(const FrostGlobalClient *c, const FrostEditor *e, uint32_t now)
{
    /* Bypass must not starve behind a continuous expression stream. It may
     * precede unsent parameter edits, never an immutable in-flight retry or route. */
    unsigned bypass_changed = bypass_requested() != ((c->dsp_mode & FROST_GLOBAL_BYPASS) != 0);
    unsigned idle = !editor_pending(e) || ((bypass_changed || global_ana_urgent(c, now)) &&
                                           !e->saved_len && !e->awaiting && !e->route_state);
    return c->state != GLB_IDLE ||
           (editor_editable(e) && idle && (int32_t)(now - c->next_check) >= 0 &&
            (global_client_wanted(c) || global_ana_due(c, now)));
}
static unsigned global_client_next(FrostGlobalClient *c, FrostEditor *e, uint8_t *p, uint32_t now)
{
    unsigned i;
    uint32_t token;
    if (c->awaiting) {
        return 0;
    }
    if (c->state == GLB_IDLE) {
        if (!global_client_wanted(c) && !global_ana_due(c, now)) {
            return 0;
        }
        token = editor_token(e);
        if (!token) {
            return 0;
        }
        /* A route-mode change or initial sync must precede an analog poll.
         * Gain/cabinet-only writes may wait for an urgent lease renewal. */
        unsigned urgent = global_ana_urgent(c, now);
        if (global_client_base_wanted(c) &&
            (!urgent || !c->known || c->dsp_mode != global_output_flags())) {
            editor_header(c->saved, FROST_GLOBAL_COMMAND, FROST_GLOBAL_REQUEST_BYTES, token);
            frost_wire_put32(c->saved + 12, FROST_GLOBAL_SET);
            frost_wire_put32(c->saved + 16, (uint32_t)(globals.in_gain_db * 10));
            frost_wire_put32(c->saved + 20, globals.cab_override);
            frost_wire_put32(c->saved + 24, global_output_flags());
        } else if (global_client_wanted(c) && !urgent) {
            editor_header(c->saved, FROST_GLOBAL_EQ_COMMAND, FROST_GLOBAL_REQUEST_BYTES, token);
            frost_wire_put32(c->saved + 4, c->eq_version);
            frost_wire_put32(
                c->saved + 12,
                FROST_GLOBAL_SET |
                    (c->eq_version == FROST_GLOBAL_EQ_VERSION ? global_eq_dsp_gains() << 8 : 0u));
            for (i = 0; i < 3u; ++i) {
                frost_wire_put32(c->saved + 16 + 4 * i, global_eq_client_word(c, i));
            }
        } else {
            editor_header(c->saved, FROST_ANALOG_COMMAND, FROST_ANALOG_REQ, token);
            frost_wire_put32(c->saved + 12, 1u); /* reconcile desired preference */
            frost_wire_put32(c->saved + 16, globals.analog_bypass);
            frost_wire_put32(c->saved + 20, 0u);
            frost_wire_put32(c->saved + 24, 0u);
            c->ana_attempted = globals.analog_bypass;
            c->ana_request_current = 1u;
        }
        c->state = GLB_SENT;
        c->retries = 0;
    } else {
        ++c->retries;
        if (c->retries > 4u) {
            if (c->saved[0] == 0x54u) {
                global_ana_failed(c, now);
                return 0;
            }
            c->state = GLB_IDLE;
            c->eq_known = 0;
            c->known = 0;
            c->next_check = now + 1000u;
            return 0;
        }
    }
    for (i = 0; i < FROST_GLOBAL_REQUEST_BYTES; ++i) {
        p[i] = c->saved[i];
    }
    return FROST_GLOBAL_REQUEST_BYTES;
}
static int global_client_reply(FrostGlobalClient *c, const uint8_t *p, unsigned n, uint32_t now)
{
    uint32_t status;
    uint32_t pause_ms; /* before the next check */
    c->awaiting = 0;
    if (c->saved[0] == 0x54u) {
        if (!p || n != FROST_ANALOG_REPLY || p[0] != 0x54u || p[1] != 0x7fu || p[2] != n || p[3] ||
            frost_wire_get32(p + 4) != FROST_ANALOG_VERSION ||
            frost_wire_get32(p + 8) != frost_wire_get32(c->saved + 8) ||
            frost_wire_get32(p + 12) != FROST_SLOT_APPLIED || frost_wire_get32(p + 16) > 1u ||
            frost_wire_get32(p + 20) > 1u || frost_wire_get32(p + 24) || frost_wire_get32(p + 28)) {
            global_ana_failed(c, now);
            return 0;
        }
        c->ana_pref = frost_wire_get32(p + 16);
        c->ana_applied = frost_wire_get32(p + 20);
        c->ana_known = 1;
        c->ana_supported = 1;
        c->ana_unsupported = 0;
        c->ana_failed = 0;
        c->ana_time = now;
        c->ana_route_valid = c->ana_request_current && c->known &&
                             c->dsp_mode == global_output_flags() &&
                             c->ana_pref == globals.analog_bypass;
        c->ana_request_current = 0u;
        c->ana_next = c->ana_route_valid ? now + FROST_ANALOG_POLL_MS : now;
        c->state = GLB_IDLE;
        return 1;
    }
    if (!p || n != FROST_GLOBAL_REPLY_BYTES || p[0] != c->saved[0] || p[1] != 0x7f || p[2] != n ||
        p[3] || frost_wire_get32(p + 8) != frost_wire_get32(c->saved + 8)) {
        return 0; /* resend */
    }
    status = frost_wire_get32(p + 12);
    if (frost_wire_get32(p + 4) != frost_wire_get32(c->saved + 4)) {
        if (c->saved[0] == 0x50u && c->eq_version == FROST_GLOBAL_EQ_VERSION &&
            frost_wire_get32(p + 4) == 1u && status == FROST_SLOT_BAD_VERSION) {
            c->eq_version = 1u;
            c->eq_known = 0;
            c->eq_refused = 2u;
            c->state = GLB_IDLE;
            c->next_check = now;
            return 0;
        }
        return 0; /* no downgrade for unrelated, mismatched or corrupt replies */
    }
    c->state = GLB_IDLE;
    if (c->saved[0] == 0x50) {
        c->eq_known = status == FROST_SLOT_APPLIED;
        if (status ==
            FROST_SLOT_DSP_LIMIT) { /* no room beside this chain: switched off, its settings kept */
            globals.eq_enabled = 0;
            globals_defer_eq_save(now);
            c->eq_refused = 1;
            c->next_check = now;
            return 0;
        }
        if (c->eq_known) {
            for (unsigned i = 0; i < 3u; ++i) {
                c->dsp_eq[i] = frost_wire_get32(p + 16 + 4 * i);
            }
            c->dsp_eq_gains = frost_wire_get32(p + 28);
        }
        pause_ms = c->eq_known ? 0u : 1000u;
        c->next_check = now + pause_ms;
        return c->eq_known;
    }
    c->known = 1;
    c->dsp_gain_ddb = (int)(int32_t)frost_wire_get32(p + 16);
    c->dsp_cab = frost_wire_get32(p + 20);
    c->dsp_mode = frost_wire_get32(p + 24);
    if (status != FROST_SLOT_APPLIED) {
        c->known = status == FROST_SLOT_BUSY;
        pause_ms = status == FROST_SLOT_BUSY ? 100u : 1000u;
        c->next_check = now + pause_ms;
        if (status != FROST_SLOT_BUSY) {
            c->known = 0;
        }
        return 0;
    }
    c->next_check = now;
    return 1;
}
#endif
