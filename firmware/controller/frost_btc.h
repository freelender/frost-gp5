/* Frost's own Bluetooth Classic link (frost_btc.c). */
#ifndef FROST_BTC_H
#define FROST_BTC_H
#include <stdint.h>
enum { FROST_BTC_OFF, FROST_BTC_SCAN, FROST_BTC_FIRST, FROST_BTC_LINK, FROST_BTC_GAVE_UP };
/* tools/bt_own.py reads these words in this order */
struct frost_btc_count {
    uint32_t calls;
    uint32_t fhs;
    uint32_t fhs_bad;
    uint32_t unfinished;
    uint32_t first;
    uint32_t first_none;
    uint32_t links;
    uint32_t lost;
    uint32_t offset;
    uint32_t fine_lt;
    uint32_t link_ms;
    uint32_t link_ms_most;
    uint32_t windows;
    uint32_t synced;
    uint32_t missed;
    uint32_t late;
    uint32_t poll;
    uint32_t null;
    uint32_t lmp;
    uint32_t other;
    uint32_t bad;
    uint32_t last_status;
    uint32_t last_lmp;
    uint32_t gap_most;
    uint32_t errors;
    uint32_t why;
    uint32_t where;
    uint32_t resets;
    uint32_t skipped;
    uint32_t irqs;
    uint32_t half;
    uint32_t half_fhs;
    /* messages queued, taken by the PC, links we ended, messages that came twice; the last 16 */
    uint32_t put;
    uint32_t sent;
    uint32_t dropped;
    uint32_t repeats;
    uint32_t ops[4];
    uint32_t searched; /* searches answered */
    /* silences of the caller of 64, 128, 256, 512 slots and more; all their slots; the windows in
     * them */
    uint32_t quiet[4];
    uint32_t quiet_slots;
    uint32_t quiet_heard;
};
extern struct frost_btc_count frost_btc_count;
/* L2CAP's packets, then the stream */
struct frost_btc_data {
    uint32_t put;
    uint32_t sent;
    uint32_t got;
    uint32_t twice;
    uint32_t full;
    uint32_t media;
    uint32_t frames;
    uint32_t bad_frames;
    uint32_t lost_media;
    uint32_t rate;
    uint32_t state;
    uint32_t played;
    uint32_t unread;
    uint32_t dropped;
    uint32_t dry;
    uint32_t hops;
};
extern struct frost_btc_data frost_btc_data;
/* frost_btc_music.c */
void frost_btc_music_reset(void);
void frost_btc_music_frame(const uint8_t *sbc, unsigned bytes);
void frost_btc_music_poll(void);
/* main loop; addr[0] the least significant byte; BLE off */
int frost_btc_start(const uint8_t addr[6]);
void frost_btc_stop(void);
int frost_btc_on(void);
void frost_btc_irq(void);  /* interrupt line 18 */
void frost_btc_poll(void); /* main loop */
/* main loop; an LMP message, up to 17 bytes; 0: no room */
int frost_btc_send(const uint8_t *message, unsigned bytes);
/* the same, up to 17 bytes of L2CAP */
int frost_btc_send_data(int start, const uint8_t *p, unsigned bytes);
/* how we hear the channels, as LMP tells it: 2 bits for each two */
void frost_btc_classify(uint8_t map[10], uint32_t ms);
/* Beside BLE: how often no window of the link ended for long; how often that was the core's fault;
 * the last time: turns overdue, the table's 16 entries and how many slots ago each turn was due */
struct frost_btc_quiet {
    uint32_t times;
    uint32_t stuck;
    uint32_t missed; /* missed: ends the interrupt didn't tell, found by the main loop */
    uint8_t overdue;
    uint8_t table[16];
    int8_t age[16];
};
extern struct frost_btc_quiet frost_btc_quiet;
void frost_btc_refill(void); /* beside BLE: place the link's turns again if none is left */
/* from that slot of the caller's clock; fewer 0: all 79 */
void frost_btc_channels(uint32_t at, int fewer, const uint8_t map[10]);
unsigned frost_btc_report(uint8_t *out, unsigned max, unsigned page);
void frost_btc_sync(uint32_t clk, uint32_t at, uint32_t fine, uint32_t *off, uint32_t *place);
unsigned frost_btc_widen(uint32_t gone, uint32_t *off, uint32_t *place);
void frost_btc_drop(void); /* end the link, wait for a call again */
/* frost_btc_link.c: the link manager on this radio */
struct frost_btc_events {
    uint16_t log[32];
    uint32_t n;
    uint32_t cipher;
    uint8_t pairing;
    uint8_t keys;
}; /* log: event | value << 8 (frost_lmp.h) */
extern struct frost_btc_events frost_btc_events;
void frost_btc_show(int on);    /* a search finds us, while there is no link */
extern uint8_t frost_btc_slots; /* 1, 3 or 5: the longest packets we take, from the next start */
/* packets good and bad, and the sum of -dBm of the good ones */
extern volatile uint32_t frost_btc_heard[3];
void frost_btc_packets(int edr); /* the caller's data comes in the 2 Mb/s types now, or not */
void frost_btc_link_start(const uint8_t addr[6]);
void frost_btc_link_up(const uint8_t peer[6], uint32_t clk, uint32_t ours);
void frost_btc_link_down(void);
void frost_btc_link_heard(const uint8_t *message, unsigned bytes);
/* the radio's interrupt; 0: no room */
int frost_btc_link_data(int start, const uint8_t *p, unsigned bytes);
void frost_btc_link_sent(const uint8_t *message);
void frost_btc_link_poll(void);
void frost_btc_stir(uint32_t v); /* a sample for the random numbers */
/* samples counted | times it started again << 16 | 1 << 24 enough to pair */
uint32_t frost_btc_random_state(void);
void frost_btc_cipher(const uint8_t *key); /* main loop; 0: off */
extern uint32_t frost_btc_after[12];
extern uint8_t frost_btc_afters; /* status | header << 16 of the packets after it */
/* The keys as they are kept (bt_keys.h): the next one to replace, then 4 of 25 bytes: used,
 * address, key, 0, 0. Main loop. */
#define FROST_BTC_KEYS_BYTES 101u
unsigned frost_btc_keys_get(uint8_t out[FROST_BTC_KEYS_BYTES]); /* gives frost_btc_keys_changed() */
void frost_btc_keys_put(const uint8_t in[FROST_BTC_KEYS_BYTES]);
unsigned frost_btc_keys_changed(void); /* another number after each pairing */
unsigned frost_btc_keys_held(void);
int frost_btc_playing(void);    /* music is on its way */
int frost_btc_gave_up(void);    /* too many errors: off until it is started again */
extern uint8_t frost_btc_slots; /* packets of up to 1, 3 or 5 slots, from the next start on */
void frost_btc_request(int on); /* bt/ble.c: start or stop; main loop */
/* accept a new pairing, for two minutes from when there is enough randomness */
void frost_btc_pair(int on);
int frost_btc_read_fhs(const uint8_t p[18], uint8_t addr[6], uint8_t *lt, uint32_t *clk);
#endif
