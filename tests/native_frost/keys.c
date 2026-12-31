/* The devices paired over Bluetooth Classic and its start with the pedal
 * (firmware/controller/bt_keys.h): power-offs, power cuts, music, and the computer asking for the
 * keys. */
#include <stdio.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#define FROST_BT_OWN 1
#include "host.c"
#include "flash_pieces.h"
/* stands in for frost_btc.c, frost_btc_link.c */
static uint8_t phones[101];
static unsigned changes;
static unsigned playing;
static unsigned gave_up;
static unsigned starts;
static unsigned stops;
static unsigned pairs;
static unsigned running;
uint8_t frost_btc_slots = 1;
unsigned frost_btc_keys_get(uint8_t out[101])
{
    memcpy(out, phones, 101);
    return changes;
}
void frost_btc_keys_put(const uint8_t in[101])
{
    memcpy(phones, in, 101);
}
unsigned frost_btc_keys_changed(void)
{
    return changes;
}
unsigned frost_btc_keys_held(void)
{
    return phones[1] + phones[26] + phones[51] + phones[76];
}
int frost_btc_playing(void)
{
    return (int)playing;
}
int frost_btc_gave_up(void)
{
    return (int)gave_up;
}
void frost_btc_request(int on)
{
    running = (unsigned)on;
    gave_up = 0;
    if (on) {
        ++starts;
    } else {
        ++stops;
    }
}
void frost_btc_pair(int on)
{
    pairs += (unsigned)on;
}
static unsigned bad;
static void check(const char *w, int ok)
{
    printf("%-74s %s\n", w, ok ? "ok" : "FAIL");
    bad |= !ok;
}
static void run(unsigned n)
{
    while (n--) {
        ge_pump(1);
        (void)ge_paint();
    }
}
static void settle(void)
{
    unsigned i;
    unsigned k = 0;
    for (i = 0; i < 6000 && k < 4; ++i) {
        run(1);
        k = ge_ready() && !save_running() && !store_job.step && !globals_due && !bt_keys.due &&
                    !bt_keys.writing
                ? k + 1
                : 0;
    }
    if (k < 4) {
        printf("not idle\n");
        bad = 1;
    }
}
static void restart(void)
{
    static uint8_t keep[sizeof host_files];
    if (fp_left) {
        fp_end(1);
    }
    memcpy(keep, host_files, sizeof keep);
    fp_pieces = 0;
    fp_cut = 0;
    fp_dead = 0;
    memset(phones, 0, sizeof phones);
    changes = 0;
    memset(&bt_keys, 0, sizeof bt_keys);
    memset(&bt_classic, 0, sizeof bt_classic);
    gave_up = 0;
    playing = 0;
    running = 0;
    pairs = 0;
    stops = 0;
    starts = 0;
    files_keys_job = 0;
    globals_next = 0;
    ge_init();
    host_load_budget = 211000u;
    memcpy(host_files, keep, sizeof keep);
    ++files_epoch;
    fw_init();
    fw_dsp_ready();
    boot_nam_on = 0;
}
static void phone(unsigned i, unsigned seed)
{
    unsigned k;
    for (k = 0; k < 25; ++k) {
        phones[1 + 25 * i + k] = k ? (uint8_t)(seed * 31 + k + 1) : 1;
    }
    ++changes;
}
static unsigned files(void)
{
    unsigned s;
    unsigned n = 0;
    uint32_t h;
    for (s = 0; s < 33; ++s) {
        h = files_header(s);
        n += h && files_word(h + 8) == FROST_BTK_FIRM;
    }
    return n;
}
/* what the computer gets of a sector: 1 = some of its data after the header, 2 = the header */
static unsigned asked(unsigned s)
{
    unsigned at;
    unsigned got = 0;
    for (at = 0; at < 4096; at += 64) {
        uint32_t a = FROST_FILES_BASE + s * 4096u + at;
        uint8_t q[7] = {
            0x7e, 5, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)(a >> 16), (uint8_t)(a >> 24), 64};
        uint8_t p[80];
        unsigned n = frost_files_host(q, 7, p, sizeof p);
        if (n == 67 && p[2]) {
            got |= at ? 1u : 2u;
        }
        a += 32;
        q[2] = (uint8_t)a;
        n = frost_files_host(q, 7, p, sizeof p);
        if (n == 67 && p[2]) {
            got |= 1u;
        }
    } /* half in this piece, half in the next */
    return got;
}
static unsigned key_sector(void)
{
    unsigned s;
    uint32_t h;
    for (s = 0; s < 33; ++s) {
        h = files_header(s);
        if (h && files_word(h + 8) == FROST_BTK_FIRM) {
            return s;
        }
    }
    return 99;
}
static void job(void)
{
    unsigned i;
    for (i = 0; i < 9000 && !fp_dead && (bt_keys.due || store_job.step); ++i) {
        store_job_tick();
        bt_keys_service(now += 50);
    }
}
int main(int c, char **v)
{
    static uint8_t image[sizeof host_files];
    static uint8_t want[101];
    static uint8_t old[101];
    unsigned i;
    unsigned k;
    unsigned total;
    unsigned cut;
    unsigned leaks = 0;
    unsigned wrong = 0;
    unsigned kept = 0;
    unsigned fresh = 0;
    unsigned held = 0;
    FILE *h = fopen(v[1], "rb");
    ts_capn = (unsigned)fread(ts_cap, 1, sizeof ts_cap, h);
    fclose(h);
    ge_init();
    host_load_budget = 211000u;
    settle();
    memcpy(image, host_files, sizeof image);
    run(20);
    check("no phone: nothing is written", !files() && !memcmp(image, host_files, sizeof image));
    phone(0, 1);
    phone(1, 2);
    memcpy(want, phones, 101);
    settle();
    check("two phones are written once", files() == 1);
    for (i = 0; i + 16 < sizeof store_buf; ++i) {
        held += !memcmp(store_buf + i, want + 8, 16);
    }
    check("  and no copy of their keys stays in the writer's buffer", !held);
    restart();
    settle();
    check("they are back after a power-off", !memcmp(phones, want, 101));
    k = key_sector();
    check("the computer sees the file, not the keys", k < 33 && asked(k) == 2);
    total = 0;
    for (i = 0; i < 33; ++i) {
        if (i != k) {
            total += asked(i) != 3;
        }
    }
    check("  and reads every other sector", !total);
    memcpy(image, host_files, sizeof image);
    ++changes;
    settle();
    check("the same pairing again writes nothing", !memcmp(image, host_files, sizeof image));
    memset(phones + 1, 0, 25);
    ++changes;
    memcpy(want, phones, 101);
    settle();
    restart();
    settle();
    check("a forgotten phone stays forgotten", !memcmp(phones, want, 101) && files() == 1);
    memcpy(image, host_files, sizeof image);
    playing = 1;
    phone(1, 9);
    memcpy(want, phones, 101);
    run(3000);
    check("nothing is written while music plays",
          !memcmp(image, host_files, sizeof image) && !store_job.step);
    playing = 0;
    settle();
    restart();
    settle();
    check("  and it is once the music stops", !memcmp(phones, want, 101));
    /* power cuts at every piece of a write */
    memcpy(image, host_files, sizeof image);
    memcpy(old, phones, 101);
    phone(2, 7);
    memcpy(want, phones, 101);
    bt_keys.due = 1;
    bt_keys.next = now;
    bt_keys.seen = changes;
    fp_pieces = 0;
    job();
    total = fp_pieces;
    for (cut = 1; cut <= total; ++cut) {
        for (k = 0; k < 8; ++k) {
            memcpy(host_files, image, sizeof image);
            ++files_epoch;
            fp_left = 0;
            fp_seed = cut * 131 + k;
            fp_dead = 0;
            fp_pieces = 0;
            fp_cut = cut;
            store_job.step = 0;
            files_writing = 0;
            files_busy = FROST_FILES_SECTORS;
            memcpy(phones, want, 101);
            bt_keys.due = 1;
            bt_keys.next = now;
            bt_keys.seen = changes;
            job();
            store_job.step = 0;
            files_writing = 0;
            files_busy = FROST_FILES_SECTORS;
            fp_cut = 0;
            fp_dead = 0;
            fp_left = 0;
            store_job_failed = 0;
            ++files_epoch;
            memset(phones, 0, 101);
            memset(&bt_keys, 0, sizeof bt_keys);
            bt_keys_service(now);
            if (!memcmp(phones, want, 101)) {
                ++fresh;
            } else if (!memcmp(phones, old, 101)) {
                ++kept;
            } else {
                ++wrong;
            }
            for (i = 0; i < 33; ++i) {
                unsigned j;
                unsigned here = 0;
                for (j = 64; j + 16 <= 192; ++j) {
                    here |= !memcmp(host_files + i * 4096 + j, want + 8, 16) ||
                            !memcmp(host_files + i * 4096 + j, old + 8, 16);
                }
                if (here && (asked(i) & 1u)) {
                    ++leaks;
                }
            }
        }
    }
    check("  nor does a cut leave them where the computer can read them", !leaks);
    printf("   %u pieces: %u old, %u new, %u damaged\n", total, kept, fresh, wrong);
    check("a power cut anywhere leaves the old or the new phones",
          total && kept && fresh && !wrong);
    memcpy(host_files, image, sizeof image);
    ++files_epoch;
    globals_factory_erase();
    restart();
    settle();
    for (i = 1; i < 101; ++i) {
        held += phones[i] != 0;
    }
    check("a factory reset forgets them", !held && !files());
    /* on with the pedal */
    restart();
    check("not at once", !starts);
    settle();
    run(4000);
    check("it comes on with the pedal, with 5-slot packets",
          starts == 1 && running && frost_btc_slots == 5);
    check("  open to a new device, as none is kept", pairs == 1);
    phone(0, 3);
    settle();
    restart();
    run(4000);
    check("with one kept it comes on closed", starts == 1 && !pairs);
    globals.bluetooth = 0;
    globals_apply_bluetooth();
    run(1000);
    check("the menu turns it off", stops == 1 && !running);
    globals.bluetooth = 1;
    globals_apply_bluetooth();
    run(1000);
    check("  and on, open to a new device", starts == 2 && running && pairs == 1);
    globals_apply_bluetooth();
    run(1000);
    check("  another setting changes nothing", starts == 2 && stops == 1 && pairs == 1);
    for (i = 0; i < 7; ++i) {
        globals.bluetooth ^= 1u;
        globals_apply_bluetooth();
    }
    run(1000);
    check("a knob turned over it ends where it stopped", stops == 2 && !running);
    globals_save(now);
    settle();
    restart();
    run(4000);
    check("saved off, it stays off after a power-off", !starts && !running && !pairs);
    globals.bluetooth = 1;
    globals_apply_bluetooth();
    run(1000);
    gave_up = 1;
    starts = 0;
    run(200);
    k = starts;
    run(4000);
    check("after too many errors it starts again, later and closed",
          !k && starts == 1 && pairs == 1);
    return bad;
}
