/* Joins Frost's own classic radio (frost_btc.c) with its link manager and pairing (frost_lmp.c);
 * only with FROST_BT_OWN. Link keys are here in RAM; bt_keys.h keeps them in the flash store.
 * Nothing here reports a key. */
#if defined(FROST_BT_OWN) || defined(FROST_BTC_HOST)
#include <string.h>
#include "frost_btc.h"
#include "frost_lmp.h"
#include "frost_l2cap.h"
#include "frost_sdp.h"
#include "frost_avdtp.h"
extern uint32_t gp5_ms(void);
extern unsigned gp5_irq_global_state(void);
extern void gp5_irq_global(int on);
#ifdef FROST_BTC_HOST
extern uint32_t btc_host_cycles(void);
#define cycles btc_host_cycles
#else
#include <nds32_intrinsic.h>
static uint32_t cycles(void)
{
    return __nds32__mfsr(NDS32_SR_PFMC0);
}
#endif
#define KEYS 4u
#define PAIRING_MS 120000u
static frost_lmp lm;
#ifdef FROST_BTC_HOST
static frost_l2cap l2;
#else
#define l2 (*(frost_l2cap *)0x80006000u) /* past what the radio uses of its exchange memory */
typedef char l2_fits[sizeof(frost_l2cap) <= 0x2000u ? 1 : -1];
#endif
static frost_sdp sdp;
static frost_avdtp av;
static struct {
    uint8_t used;
    uint8_t addr[6];
    uint8_t key[16];
} keys[KEYS];
static uint32_t pair_until;
static uint8_t pairing;
static uint8_t pair_waits;
static uint8_t oldest;
static volatile uint8_t keys_changed;
struct frost_btc_events frost_btc_events;
uint8_t frost_btc_slots = 1;
#define BITPOOL 53u /* the most music bits we ask for */
#define RATE 7u     /* what the caller is asked to send (frost_lmp.h): no FEC, 5 slots */

/* Randomness for the pairing. Source: the CPU's cycle count at every interrupt of the radio, and
 * where in the slot a packet came. The interrupt only stirs a pool; the main loop hashes it into a
 * secret state (SHA-256), and each output replaces the state by its hash, so that nobody finds
 * earlier outputs from a later state. Nothing is given before RANDOM_NEED samples counted. A sample
 * counts only when the time since the one before is none of the last 16 and doesn't go on as a
 * straight line; after RANDOM_STUCK in a row that don't, the count starts again. Each is taken for
 * 1/8 of a bit. That is an assumption, not a measurement: these checks find a source that repeats,
 * not one that somebody could calculate. */
#define RANDOM_BITS 128u /* the keys are P-192's: 96 bits of strength */
#define RANDOM_PER_BIT 8u
#define RANDOM_NEED (RANDOM_BITS * RANDOM_PER_BIT)
#define RANDOM_STUCK 160u /* as SP 800-90B 4.4.1: 1 + 20 / (1/8) */
static struct {
    uint32_t pool[8];
    uint32_t gap[16];
    uint32_t last;
    uint8_t at;
    uint8_t stale;
    uint8_t waiting;
    uint8_t restarts;
    uint16_t count;
} noise;                        /* the interrupt's */
static uint8_t secret[32];      /* the main loop's */
void frost_btc_stir(uint32_t v) /* the radio's interrupt, or with interrupts off */
{
    uint32_t c = cycles();
    uint32_t gap = c - noise.last;
    uint32_t g1 = noise.gap[(noise.at - 1u) & 15u];
    uint32_t g2 = noise.gap[(noise.at - 2u) & 15u];
    uint32_t *p = &noise.pool[noise.at & 7u];
    unsigned i;
    unsigned seen = gap - g1 == g1 - g2;
    for (i = 0; i < 16u; i++) {
        seen |= noise.gap[i] == gap;
    }
    *p = ((*p << 7 | *p >> 25) ^ v) + c;
    noise.last = c;
    noise.gap[noise.at++ & 15u] = gap;
    if (noise.waiting < 255u) {
        noise.waiting++;
    }
    if (!seen) {
        noise.stale = 0;
        if (noise.count < RANDOM_NEED) {
            noise.count++;
        }
    } else {
        ++noise.stale;
        if (noise.stale >= RANDOM_STUCK) {
            noise.stale = 0;
            noise.count = 0;
            if (noise.restarts < 255u) {
                noise.restarts++;
            }
        }
    }
}
static int random_ready(void)
{
    return *(volatile uint16_t *)&noise.count >= RANDOM_NEED;
}
uint32_t frost_btc_random_state(void)
{
    return noise.count | (uint32_t)noise.restarts << 16 | (uint32_t)random_ready() << 24;
}
/* main loop: the pool, and more, into the secret state */
static void random_absorb(const uint8_t *more, unsigned n)
{
    static const uint8_t tag = 1;
    frost_sha256_ctx h;
    uint32_t in[10];
    unsigned g = gp5_irq_global_state();
    gp5_irq_global(0);
    memcpy(in, noise.pool, 32);
    noise.waiting = 0;
    if (g) {
        gp5_irq_global(1);
    }
    in[8] = cycles();
    in[9] = gp5_ms();
    frost_sha256_init(&h);
    frost_sha256_update(&h, &tag, 1);
    frost_sha256_update(&h, secret, sizeof secret);
    frost_sha256_update(&h, (const uint8_t *)in, sizeof in);
    frost_sha256_update(&h, more, n);
    frost_sha256_final(&h, secret);
    frost_ssp_wipe(in, sizeof in);
}
/* main loop; 0: not yet, and out is left alone */
static int random_bytes(void *ctx, uint8_t *out, uint8_t n)
{
    uint8_t in[33];
    uint8_t h[32];
    (void)ctx;
    if (!random_ready()) {
        return 0;
    }
    random_absorb(0, 0);
    while (n) {
        uint8_t k = n < 32u ? n : 32u;
        memcpy(in + 1, secret, 32);
        in[0] = 2;
        frost_sha256(in, sizeof in, h);
        memcpy(out, h, k);
        out += k;
        n = (uint8_t)(n - k);
        in[0] = 3;
        frost_sha256(in, sizeof in, secret);
    }
    frost_ssp_wipe(in, sizeof in);
    frost_ssp_wipe(h, sizeof h);
    return 1;
}
static int key_find(void *ctx, const uint8_t a[6], uint8_t key[16])
{
    unsigned i;
    (void)ctx;
    for (i = 0; i < KEYS; i++) {
        if (keys[i].used && !memcmp(keys[i].addr, a, 6)) {
            memcpy(key, keys[i].key, 16);
            return 1;
        }
    }
    return 0;
}
static void key_delete(void *ctx, const uint8_t a[6])
{
    unsigned i;
    (void)ctx;
    for (i = 0; i < KEYS; i++) {
        if (keys[i].used && !memcmp(keys[i].addr, a, 6)) {
            frost_ssp_wipe(&keys[i], sizeof keys[i]);
        }
    }
}
static void key_store(void *ctx, const uint8_t a[6], const uint8_t key[16])
{
    unsigned i;
    key_delete(ctx, a);
    for (i = 0; i < KEYS && keys[i].used; i++) {
    }
    if (i == KEYS) {
        i = oldest % KEYS;
        oldest = (uint8_t)((i + 1u) % KEYS);
    }
    keys[i].used = 1;
    memcpy(keys[i].addr, a, 6);
    memcpy(keys[i].key, key, 16);
    keys_changed++;
}
/* Only a new pairing counts as a change. A caller that says it lost its key makes key_delete forget
 * it until the pedal is switched off, no longer: anyone can say so, in a paired device's name. */
unsigned frost_btc_keys_changed(void)
{
    return keys_changed;
}
unsigned frost_btc_keys_held(void)
{
    unsigned i;
    unsigned n = 0;
    for (i = 0; i < KEYS; i++) {
        n += keys[i].used;
    }
    return n;
}
unsigned frost_btc_keys_get(uint8_t out[FROST_BTC_KEYS_BYTES])
{
    unsigned i;
    unsigned n;
    unsigned g = gp5_irq_global_state();
    memset(out, 0, FROST_BTC_KEYS_BYTES);
    gp5_irq_global(0);
    out[0] = oldest;
    n = keys_changed;
    for (i = 0; i < KEYS; i++) {
        if (keys[i].used) {
            out[1u + 25u * i] = 1;
            memcpy(out + 2u + 25u * i, keys[i].addr, 6);
            memcpy(out + 8u + 25u * i, keys[i].key, 16);
        }
    }
    if (g) {
        gp5_irq_global(1);
    }
    return n;
}
void frost_btc_keys_put(const uint8_t in[FROST_BTC_KEYS_BYTES])
{
    unsigned i;
    unsigned g = gp5_irq_global_state();
    gp5_irq_global(0);
    oldest = (uint8_t)(in[0] % KEYS);
    for (i = 0; i < KEYS; i++) {
        frost_ssp_wipe(&keys[i], sizeof keys[i]);
        if (in[1u + 25u * i] == 1u) {
            keys[i].used = 1;
            memcpy(keys[i].addr, in + 2u + 25u * i, 6);
            memcpy(keys[i].key, in + 8u + 25u * i, 16);
        }
    }
    if (g) {
        gp5_irq_global(1);
    }
    random_absorb(in, FROST_BTC_KEYS_BYTES); /* secrets of earlier pairings; not counted */
}
typedef char keys_fit[1u + 25u * KEYS == FROST_BTC_KEYS_BYTES ? 1 : -1];
static int send(void *ctx, const uint8_t *p, uint8_t n)
{
    (void)ctx;
    return frost_btc_send(p, n);
}
static void set_encryption(void *ctx, const frost_lmp_crypt *c)
{
    (void)ctx;
    frost_btc_events.cipher = c->on ? 0x100u | c->key_size : 0;
    frost_btc_cipher(c->on && c->key_size == 16u ? c->key : 0);
}
static void note(unsigned ev, uint32_t v)
{
    uint16_t *slot = &frost_btc_events.log[frost_btc_events.n++ & 31u];
    uint16_t low = (uint16_t)ev;
    uint16_t high = (uint16_t)(v > 255u ? 255u << 8 : v << 8); /* the log keeps a byte of v */
    *slot = low | high;
}
static int l2_send(void *ctx, int start, const uint8_t *p, uint16_t n)
{
    (void)ctx;
    return frost_btc_send_data(start, p, n);
}
static void l2_event(void *ctx, int ev, uint32_t v)
{
    (void)ctx;
    note(0x40u | (unsigned)ev, v);
}
static void av_event(void *ctx, int ev, uint32_t v)
{
    (void)ctx;
    note(0x60u | (unsigned)ev, ev == FROST_AVDTP_EV_REJECTED ? v >> 8 : v);
    if (ev == FROST_AVDTP_EV_STATE) {
        frost_btc_music_reset();
    }
}
static void av_frame(void *ctx, const frost_a2dp_frame *f)
{
    (void)ctx;
    if (!(f->flags & FROST_A2DP_FRAGMENT)) {
        frost_btc_music_frame(f->data, f->len);
    }
}
static void event(void *ctx, int ev, uint32_t v)
{
    (void)ctx;
    note((unsigned)ev, v);
    if (ev == FROST_LMP_EV_CONNECTED) {
        unsigned g = gp5_irq_global_state();
        gp5_irq_global(0);
        frost_l2cap_link_up(&l2);
        if (g) {
            gp5_irq_global(1);
        }
    }
    if (ev == FROST_LMP_EV_ENCRYPTION_ON) {
        frost_l2cap_set_encrypted(&l2, 1);
    }
    if (ev == FROST_LMP_EV_ENCRYPTION_OFF) {
        frost_l2cap_set_encrypted(&l2, 0);
    }
    if (ev == FROST_LMP_EV_PAIRED) {
        pairing = 0;
    }
    if (ev == FROST_LMP_EV_DROP_LINK) {
        frost_btc_drop();
    }
}

static void set_afh(void *ctx, uint32_t instant, uint8_t mode, const uint8_t map[10])
{
    (void)ctx;
    frost_btc_channels(instant, mode, map);
} /* it counts slots, like the clock */
static void classify(void *ctx, uint8_t map[10])
{
    (void)ctx;
    frost_btc_classify(map, gp5_ms());
}
static void set_packet_table(void *ctx, uint8_t table)
{
    (void)ctx;
    frost_btc_packets(table);
}

void frost_btc_link_start(const uint8_t addr[6]) /* before the radio starts */
{
    frost_lmp_config c;
    frost_lmp_ops o;
    memset(&c, 0, sizeof c);
    memset(&o, 0, sizeof o);
    memcpy(c.local_addr, addr, 6);
    c.max_slots = frost_btc_slots; /* longer packets aren't measured yet */
    c.rate = frost_btc_slots == 5u ? RATE : 0;
    c.edr = 0;
    o.set_packet_table = set_packet_table;
    c.drift_ppm = 50;
    c.ecc_limit = 4u * FROST_ECC_MUL32_PER_FIELD;
    o.send = send;
    o.set_encryption = set_encryption;
    o.key_find = key_find;
    o.key_store = key_store;
    o.key_delete = key_delete;
    o.random = random_bytes;
    o.event = event;
    o.set_afh = set_afh;
    o.classify = classify;
    memset(&frost_btc_events, 0, sizeof frost_btc_events);
    pairing = 0;
    random_absorb(addr, 6); /* no two pedals start alike */
    frost_lmp_init(&lm, &c, &o);
    {
        frost_l2cap_config lc;
        frost_l2cap_ops lo;
        frost_sdp_config sc;
        frost_avdtp_config ac;
        frost_avdtp_ops ao;
        memset(&lc, 0, sizeof lc);
        memset(&lo, 0, sizeof lo);
        memset(&sc, 0, sizeof sc);
        memset(&ac, 0, sizeof ac);
        memset(&ao, 0, sizeof ao);
        lc.fragment = 17;
        lo.send = l2_send;
        lo.event = l2_event; /* DM1 */
        frost_l2cap_init(&l2, &lc, &lo);
        frost_sdp_init(&sdp, &l2, &sc);
        ac.max_bitpool = BITPOOL;
        ao.event = av_event;
        ao.frame = av_frame;
        frost_avdtp_init(&av, &l2, &ac, &ao);
    }
}
void frost_btc_pair(int on)
{
    pair_waits = (uint8_t)(on != 0);
    pairing = pair_waits;
    pair_until = gp5_ms() + PAIRING_MS;
}
/* From the radio, in its interrupt or with interrupts off */
void frost_btc_link_up(const uint8_t peer[6], uint32_t clk, uint32_t ours)
{
    frost_lmp_link_up(&lm, peer, clk * 2u, (uint16_t)(((ours - clk) >> 1) & 0x7FFFu));
}
void frost_btc_link_down(void)
{
    frost_lmp_link_down(&lm, 0x08);
    frost_l2cap_link_down(&l2);
}
int frost_btc_link_data(int start, const uint8_t *p, unsigned n)
{
    return frost_l2cap_acl_rx(&l2, start, p, (uint16_t)n);
}
void frost_btc_link_heard(const uint8_t *p, unsigned n)
{
    frost_lmp_rx(&lm, p, (uint8_t)n);
}
void frost_btc_link_sent(const uint8_t *p)
{
    frost_lmp_acked(&lm, p, 2);
}

/* Twice a second: is the caller heard well? Seen with a phone (2026-12-25): perfect beside the
 * pedal, 40 to 90 % of the music lost at 2 m, and it was never asked for more power. */
#define FAINT_DBM 50u /* good packets weaker than -50 dBm on average, */
#define FAINT_BAD 2u  /* or more than 2 of 100 broken */
static uint8_t heard_dbm;
static uint8_t heard_bad;
static void judge_power(uint32_t ms)
{
    static uint32_t at;
    static uint32_t was[3];
    uint32_t good;
    uint32_t bad;
    uint32_t sum;
    uint32_t k;
    if (ms - at < 500u) {
        return;
    }
    good = frost_btc_heard[0] - was[0];
    bad = frost_btc_heard[1] - was[1];
    sum = frost_btc_heard[2] - was[2];
    at = ms;
    for (k = 0; k < 3u; k++) {
        was[k] = frost_btc_heard[k];
    }
    if (good + bad < 20u) {
        return; /* no music: nothing to judge by */
    }
    heard_dbm = (uint8_t)(good ? sum / good : 127u);
    heard_bad = (uint8_t)(100u * bad / (good + bad));
    frost_lmp_louder(&lm, heard_dbm > FAINT_DBM || heard_bad > FAINT_BAD);
}
void frost_btc_link_poll(void) /* main loop */
{
    unsigned i;
    unsigned open;
    if (noise.waiting >= 64u) {
        random_absorb(0, 0);
    }
    if (pairing && pair_waits) {
        pair_until = gp5_ms() + PAIRING_MS;
        pair_waits = (uint8_t)!random_ready();
    } /* the two minutes begin when it can */
    if (pairing && (int32_t)(gp5_ms() - pair_until) >= 0) {
        pairing = 0;
    }
    open = pairing && random_ready();
    frost_lmp_allow_pairing(&lm, (int)open);
    frost_btc_events.pairing = (uint8_t)open;
    frost_btc_show((int)open);
    frost_btc_events.keys = (uint8_t)frost_btc_keys_held();
    judge_power(gp5_ms());
    frost_lmp_poll(&lm, gp5_ms());
    for (i = 0; i < 12u; i++) {
        frost_l2cap_poll(&l2, gp5_ms());
        if (frost_l2cap_idle(&l2)) {
            break;
        }
    } /* a piece a call */
    frost_avdtp_poll(&av, gp5_ms());
    frost_btc_music_poll();
    frost_btc_data.media = av.rx.packets;
    frost_btc_data.frames = av.rx.frames;
    frost_btc_data.lost_media = av.rx.lost;
    frost_btc_data.bad_frames = av.rx.bad_frames + av.rx.crc_errors + av.rx.bad_packets;
    frost_btc_data.state = av.state;
    frost_btc_data.rate = av.sbc.rate_hz;
}
#endif
