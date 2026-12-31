#ifndef FROST_BT_KEYS_H
#define FROST_BT_KEYS_H
/* Frost's own Bluetooth Classic link (frost_btc.c; Bluetooth audio) comes on with the pedal, and
 * the devices paired with it outlive a power-off. Main loop only. SYSTEM > BLUETOOTH turns it on
 * and off with Bluetooth MIDI. A new device can pair for two minutes after that setting is turned
 * on, and after the pedal starts with no device kept. The keys are file btk-0 of the flash store,
 * written in the background only after a pairing, and never begun while music plays over Bluetooth.
 * flash_files.h refuses to read them out, over USB or Bluetooth. A factory reset erases them. 'F'
 * 'K' 2 | next record to replace | 4 records of 25 bytes: used, address (6), key (16), 0, 0 | 0 */
#include "preset_store.h"
#include "frost_btc.h"
#define FROST_BTK_FIRM 0x4b544246u /* "FBTK" */
#define FROST_BTK_BYTES 128u
#define FROST_BTK_WAIT_MS 500u
#define FROST_BTC_BOOT_MS 4000u   /* after the sound and the screen are up */
#define FROST_BTC_TURN_MS 600u    /* the knob may pass over ON and OFF */
#define FROST_BTC_AGAIN_MS 10000u /* after too many errors */
static struct {
    unsigned loaded;
    unsigned seen;
    unsigned due;
    unsigned writing;
    uint32_t next;
} bt_keys;
static struct {
    unsigned known;
    unsigned want;
    unsigned on;
    unsigned pair;
    unsigned boot;
    uint32_t at;
} bt_classic;
static void bt_keys_load(void)
{
    unsigned i;
    uint8_t rec[FROST_BTC_KEYS_BYTES];
    uint32_t d;
    if (bt_keys.loaded) {
        return;
    }
    bt_keys.loaded = 1;
    d = store_group(FROST_BTK_FIRM, "btk-0", FROST_BTK_BYTES);
    if (d && FROST_FILE_AT(d)[0] == 0x46 && FROST_FILE_AT(d)[1] == 0x4b &&
        FROST_FILE_AT(d)[2] == 2) {
        for (i = 0; i < sizeof rec; ++i) {
            rec[i] = FROST_FILE_AT(d + 3u)[i];
        }
        frost_btc_keys_put(rec);
    }
    bt_keys.seen = frost_btc_keys_get(rec);
    for (i = 0; i < sizeof rec; ++i) {
        ((volatile uint8_t *)rec)[i] = 0;
    }
}
static void bt_keys_service(uint32_t now) /* after the other savers */
{
    unsigned i;
    unsigned gen;
    uint8_t rec[FROST_BTC_KEYS_BYTES];
    uint32_t d;
    bt_keys_load();
    if (store_job_failed == FROST_BTK_FIRM) {
        store_job_failed = 0;
        bt_keys.due = 1;
        bt_keys.next = now + 5000u;
    }
    gen = frost_btc_keys_changed();
    if (gen != bt_keys.seen) {
        bt_keys.seen = gen;
        bt_keys.due = 1;
        bt_keys.next = now + FROST_BTK_WAIT_MS;
    }
    if (store_job.step) {
        return;
    }
    if (bt_keys.writing) {
        files_keys_job = 0;
        bt_keys.writing = 0;
        for (i = 0; i < FROST_BTK_BYTES; ++i) {
            store_buf[i] = 0;
        }
    } /* no copy of the keys stays here */
    if (!bt_keys.due || (int32_t)(now - bt_keys.next) < 0 || frost_btc_playing()) {
        return;
    }
    if (files_host_written && (uint32_t)(now - files_host_write_ms) < FROST_STORE_GUARD_MS) {
        return;
    }
    (void)frost_btc_keys_get(rec);
    for (i = 0; i < FROST_BTK_BYTES; ++i) {
        store_buf[i] = 0;
    }
    store_buf[0] = 0x46;
    store_buf[1] = 0x4b;
    store_buf[2] = 2;
    for (i = 0; i < sizeof rec; ++i) {
        store_buf[3u + i] = rec[i];
        ((volatile uint8_t *)rec)[i] = 0;
    }
    d = store_group(FROST_BTK_FIRM, "btk-0", FROST_BTK_BYTES);
    for (i = 0; d && i < FROST_BTK_BYTES && FROST_FILE_AT(d)[i] == store_buf[i]; ++i) {
    }
    bt_keys.due = 0;
    bt_keys.writing = 1;
    if (d && i == FROST_BTK_BYTES) {
        return; /* nothing new */
    }
    files_keys_job = 1;
    if (!store_write_group(FROST_BTK_FIRM, "btk-0", FROST_BTK_BYTES)) {
        files_keys_job = 0;
        bt_keys.due = 1;
        bt_keys.next = now + 5000u;
    }
}
/* A factory reset, which erased the file: the ones in RAM go too. */
static void bt_keys_forget(void)
{
    uint8_t rec[FROST_BTC_KEYS_BYTES];
    unsigned i;
    for (i = 0; i < sizeof rec; ++i) {
        rec[i] = 0;
    }
    frost_btc_keys_put(rec);
    bt_keys.loaded = 1;
    bt_keys.due = 0;
    bt_keys.seen = frost_btc_keys_changed();
}
/* The saved setting: at the start, and whenever the menu applies it. */
static void bt_classic_set(unsigned on, uint32_t now)
{
    if (!bt_classic.known) {
        bt_classic.known = 1;
        bt_classic.want = on;
        bt_classic.on = 0;
        bt_classic.pair = 0;
        bt_classic.boot = 1;
        bt_classic.at = now + FROST_BTC_BOOT_MS;
        return;
    }
    if (on == bt_classic.want) {
        return;
    }
    bt_classic.want = on;
    bt_classic.pair = on;
    bt_classic.at = now + FROST_BTC_TURN_MS;
}
static void bt_classic_service(uint32_t now)
{
    bt_keys_load();
    if (!bt_classic.known || (int32_t)(now - bt_classic.at) < 0) {
        return;
    }
    bt_classic.at = now;
    if (bt_classic.on && bt_classic.want && frost_btc_gave_up()) {
        bt_classic.on = 0;
        bt_classic.at = now + FROST_BTC_AGAIN_MS;
        return;
    }
    if (bt_classic.on != bt_classic.want) {
        bt_classic.on = bt_classic.want;
        if (bt_classic.on) {
            frost_btc_slots = 5;
        }
        frost_btc_request((int)bt_classic.on);
        if (bt_classic.boot && bt_classic.on && !frost_btc_keys_held()) {
            bt_classic.pair = 1;
        }
        bt_classic.boot = 0;
    }
    if (bt_classic.pair && bt_classic.on) {
        frost_btc_pair(1);
    }
    bt_classic.pair = 0;
}
#endif
