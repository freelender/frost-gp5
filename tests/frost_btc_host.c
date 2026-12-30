/* A simulated Bluetooth Classic core and one caller, for firmware/controller/frost_btc.c. Time in
 * us of the pedal's clock. */
#define FROST_BTC_HOST 1
#include "firmware/controller/frost_btc.c"
#include "firmware/controller/frost_btc_link.c"
#define GP5_SAMPLE_RATE 48000u
#define NDS32_SR_PFMC0 0
static uint32_t __nds32__mfsr(int r)
{
    (void)r;
    return btc_host_cycles();
}
static int playing;
int frost_bts_play(int on)
{
    return playing = on;
}
void frost_bts_rate(uint32_t r)
{
    (void)r;
}
#include "firmware/controller/frost_btc_music.c"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
static uint32_t reg[0x400 / 4];
static uint16_t mem[0x4000 / 2];
static double t;
/* the caller's slot grid: slot k starts at t0 + k * 625 * rate */
static double caller_t0;
static double caller_rate;
/* our clock at t = 0; the caller's at its slot 0 */
static uint32_t base;
static uint32_t caller_clk;
static uint32_t pend;
/* the entry the core is at; times one was written under it */
static int running = -1;
static int over;
static int calling;
static int silent;
static int irqs_off;
static int wedge;
static int fault_at;
static int corrupt;
static int answer_only;
static double irq_delay;
static unsigned rx_at; /* which receive descriptor is next */
/* switched off in the middle of a window: it skips the later ones until a reset */
static int stuck;
static int resets;
/* what the caller asks, one after the other's answer; the last one wants none */
static const uint8_t asks[8][12] = {{37 << 1, 8, 2, 0, 1, 0},
                                    {39 << 1, 0xFF},
                                    {254, 3, 1, 2},
                                    {51 << 1},
                                    {1 << 1, 0},
                                    {19 << 1},
                                    {49 << 1},
                                    {11 << 1}};
static uint8_t replies[20][20];
static int asked;
static int answered;
static int waiting;
static int twice;
static int repeat;
static int again;
static unsigned seqn;
/* L2CAP: the caller's pieces (LLID, length, bytes); ours
   as they came: LLID | length << 3, bytes */
static uint8_t to_send[8][20];
static uint8_t came[600];
static int pieces;
static int piece;
static int came_n;
static int big;
static uint8_t caller_addr[6] = {0x56, 0x34, 0x12, 0x9A, 0xBC, 0xDE};
static struct {
    int early;
    int bad_parity;
    int window_us;
    int every;
    int irq_calls;
    int heard;
    int fresh;
    int wrong_clock;
    int first_after;
} sim;
/* the CPU's cycle count: 426.67 a us, and up to 1023 more by chance; or as h_stir says */
static uint32_t chance = 1;
static uint32_t set_cycles;
static int cycles_set;
uint32_t btc_host_cycles(void)
{
    if (cycles_set) {
        return set_cycles;
    }
    chance ^= chance << 13;
    chance ^= chance >> 17;
    chance ^= chance << 5;
    return (uint32_t)(uint64_t)(t * 1280.0 / 3.0) + (chance & 1023u);
}
uint32_t gp5_ms(void)
{
    return (uint32_t)(t / 1000.0);
}
unsigned gp5_irq_global_state(void)
{
    return !irqs_off;
}
void gp5_irq_global(int on)
{
    irqs_off = !on;
}
static uint32_t halves(void)
{
    return (uint32_t)((uint64_t)(t / 312.5) + 2ull * base) & 0x0FFFFFFFu;
}
static uint32_t slot_at(double x)
{
    return ((uint32_t)(uint64_t)(x / 625.0) + base) & CLK;
}
uint32_t btc_host_read(uint32_t a)
{
    if (a == CLOCK) {
        return halves();
    }
    if (a == IRQ_NOW) {
        return pend & reg[IRQ_ON / 4];
    }
    return reg[a / 4];
}
void btc_host_write(uint32_t a, uint32_t v)
{
    if (a == IRQ_CLEAR) {
        pend &= ~v;
        return;
    }
    if (a == CTRL) {
        if (v >> 30) {
            stuck = 0;
            resets++;
        }
        v &= ~(3u << 30);
    }
    if (a == RX_FIRST) {
        rx_at = 0;
    }
    reg[a / 4] = v;
}
uint16_t btc_host_mem(uint32_t a)
{
    return mem[a / 2];
}
void btc_host_mem_set(uint32_t a, uint16_t v)
{
    if (a < 0x40u && !(a & 3u) && v == 1u) { /* a window: its slot must still be ahead */
        uint32_t n = slot_at(t);
        uint32_t d = ((a >> 2) - n) & 15u;
        double left = d * 625.0 - (t - 625.0 * (double)(uint64_t)(t / 625.0));
        if (left < 300.0) {
            sim.early++; /* the core reads it 230 us before its slot */
        }
    }
    if (a < 0x40u && !(a & 3u) && v != 1u && mem[a / 2] == 1u && s.state == FROST_BTC_LINK &&
        s.steady) { /* nor may one be taken away under its eyes */
        uint32_t n = slot_at(t);
        uint32_t d = ((a >> 2) - n) & 15u;
        if (d * 625.0 - (t - 625.0 * (double)(uint64_t)(t / 625.0)) < 300.0) {
            sim.early++;
        }
    }
    if (running >= 0 && a == (uint32_t)running && v == 1u) {
        over++;
        reg[WHY / 4] = 1u << 9;
        pend |= I_ERROR;
    } /* seen on the pedal: 0x200 */
    mem[a / 2] = v;
}
static unsigned llid = 3u;
static void deliver(unsigned type, const uint8_t *body, unsigned n, double when)
{
    unsigned d = reg[RX_FIRST / 4];
    unsigned i;
    unsigned k;
    for (k = 0; k < rx_at; k++) {
        d = mem[d / 2] & 0x7FFFu;
    }
    if (mem[d / 2] & 0x8000u) {
        reg[WHY / 4] = 1u << 19;
        pend |= I_ERROR;
        return;
    }
    mem[(d + 2) / 2] = (uint16_t)(corrupt ? 2u : 0u);
    if (type == 3u && !twice) {
        seqn ^= 1u;
    }
    {
        unsigned flags = 1u;
        unsigned seq_bit = type == 3u ? seqn << 9 : 0u;
        if (type == 2u) {
            flags = 0x280u;
        }
        mem[(d + 4) / 2] = (uint16_t)(type << 3 | flags | seq_bit);
    }
    if ((type == 3u && n < 200u) || type == 15u) {
        mem[(d + 6) / 2] = (uint16_t)(llid | 4u | n << 3);
    }
    unsigned buffer_at = (type == 3u || type == 15u) && llid != 3u ? 10u : 12u;
    for (i = 0; i < n; i += 2u) {
        mem[(mem[(d + buffer_at) / 2] + i) / 2] = (uint16_t)(body[i] | body[i + 1u] << 8);
    }
    mem[(d + 8u) / 2] = (uint16_t)((rx_at * 26u) << 8 | 0xC4u); /* the channel; -60 dBm */
    mem[d / 2] |= 0x8000u;
    rx_at = (rx_at + 1u) % RXN;
    (void)when;
}
static void stamp(double start) /* the access code's end, 68 us after the packet's start */
{
    double x = start + 68.0;
    uint32_t s0 = slot_at(x);
    unsigned f = (unsigned)(x - 625.0 * (double)(uint64_t)(x / 625.0));
    mem[(LINK + L_AT0) / 2] = (uint16_t)s0;
    mem[(LINK + L_AT1) / 2] = (uint16_t)(s0 >> 16);
    mem[(LINK + L_AT_FINE) / 2] = (uint16_t)(f | 0x8000u);
}
static double grid(double after,
                   uint32_t *k) /* the caller's first slot start at or after that time */
{
    double n = (after - caller_t0) / (625.0 * caller_rate);
    uint64_t i = n <= 0 ? 0 : (uint64_t)n;
    while (caller_t0 + (double)i * 625.0 * caller_rate < after) {
        i++;
    }
    *k = (caller_clk + (uint32_t)i) & CLK;
    return caller_t0 + (double)i * 625.0 * caller_rate;
}
static int searching;
static unsigned found_n;
static uint8_t found[80];
static int too_early;
static uint32_t hop_at;
static int hop_to;
static int hop_was;
static int deaf;
static double window(uint32_t e, double start) /* one entry; returns when it ends */
{
    unsigned mode = mem[LINK / 2] & 31u;
    unsigned w = mem[(LINK + L_WINDOW) / 2];
    unsigned tries = mem[(LINK + L_TRIES) / 2] & 255u;
    unsigned i;
    double len = w & 0x8000u ? (w & 0x7FFFu) * 625.0 : w;
    uint32_t k;
    double g;
    (void)e;
    sim.window_us = (int)len;
    if (mode == 9u) { /* a search: our FHS, then our name */
        unsigned d = mem[(LINK + L_TX) / 2];
        unsigned i2;
        unsigned d2;
        if (!searching || mem[(LINK + L_ADDR) / 2] != 0x8B33u ||
            mem[(LINK + L_ADDR) / 2 + 1] != 0x9Eu) {
            return start + len;
        }
        d2 = mem[d / 2] & 0x7FFFu;
        found_n = mem[(d2 + 4) / 2] >> 3;
        found[0] = (uint8_t)(mem[(d + 2) / 2] >> 3 & 15u);
        found[1] = (uint8_t)(mem[(d2 + 2) / 2] >> 3 & 15u);
        for (i2 = 0; i2 < 18u; i2++) {
            found[2 + i2] = (uint8_t)(mem[(mem[(d + 8) / 2] + i2) / 2] >> (i2 & 1u) * 8u);
        }
        for (i2 = 0; i2 < found_n && i2 < 40u; i2++) {
            found[20 + i2] = (uint8_t)(mem[(mem[(d2 + 6) / 2] + i2) / 2] >> (i2 & 1u) * 8u);
        }
        mem[d / 2] |= 0x8000u;
        mem[d2 / 2] |= 0x8000u;
        searching--;
        return start + 3000.0;
    }
    if (mode == M_WAIT) {
        uint8_t fhs[18];
        if (!calling || mem[(LINK + L_ADDR) / 2] != 0x0201u) {
            return start + len; /* our address, to be called by */
        }
        mem[LINK / 2] = M_ANSWER;
        if (answer_only) {
            answer_only = 0;
            return start + 1e9;
        }
        g = grid(start + 1250.0, &k);
        if (k & 1u) {
            g = grid(g + 1.0, &k);
        }
        frost_btc_fhs(fhs, caller_addr, 0x5A020Cu, 5, k >> 1, 0, 1);
        if (sim.bad_parity) {
            fhs[0] ^= 1u;
        }
        stamp(g);
        deliver(2, fhs, 18, g);
        calling = 0;
        waiting = 0;
        answered = 0;
        asked = 0;
        sim.fresh = 1;
        return g + 625.0;
    }
    for (i = 0; i < tries; i++) {
        double open = start + 1250.0 * i + mem[(LINK + L_FINE) / 2];
        if (mem[(LINK + L_ADDR) / 2] != 0x3456u || (mem[(LINK + L_ID) / 2] >> 8 & 7u) != 5u) {
            break; /* the caller's channel */
        }
        g = grid(open, &k);
        if (g - open > 14.5 && g <= open + len) {
            too_early++;
            continue;
        } /* as the pedal's core: opened long before the packet it hears nothing */
        if (g <= open + len && !(k & 1u) && !silent &&
            (sim.fresh ||
             (k >> 1) % (unsigned)sim.every == 0u)) /* POLL in every turn until answered */ {
            if (sim.first_after) {
                sim.first_after--;
                continue;
            } /* its first POLLs weren't heard */
            if (((slot_at(start + 1.0) + 2u * i +
                  (uint32_t)(mem[(LINK + L_OFF0) / 2] | mem[(LINK + L_OFF1) / 2] << 16) - k) &
                 CLK) != 0u) {
                sim.wrong_clock++;
                continue;
            }
            { /* from the slot it said the caller is on its new channels: with the old ones we hear
                 nothing */
                int now_fewer = hop_at && (int32_t)((k - hop_at) << 5) >= 0 ? hop_to : hop_was;
                int i2;
                int same = 1;
                for (i2 = 0; i2 < 5; i2++) {
                    unsigned expected = 0xFFFFu;
                    if (now_fewer) {
                        expected = i2 == 4 ? 0x7000u : 0x0F0Fu;
                    } else if (i2 == 4) {
                        expected = 0x7FFFu;
                    }
                    same &= mem[(LINK + L_MAP) / 2 + i2] == expected;
                }
                if ((mem[(LINK + L_ID) / 2] >> 14 & 1u) != (unsigned)now_fewer || !same) {
                    deaf++;
                    continue;
                }
            }
            stamp(g);
            sim.heard++;
            sim.fresh = 0;
            { /* our packet in the next slot carries what the send descriptor holds; the caller
                 acknowledges it */
                unsigned d = mem[(LINK + L_TX) / 2];
                unsigned n;
                unsigned j;
                if (d && !(mem[d / 2] & 0x8000u) && sim.heard > 1) {
                    n = mem[(d + 4) / 2] >> 3 & 1023u;
                    if (answered < 20 && n < 20u && (mem[(d + 2) / 2] & 0x7Fu) == (5u | 3u << 3) &&
                        (mem[(d + 4) / 2] & 7u) == 7u) {
                        replies[answered][0] = (uint8_t)n;
                        for (j = 0; j < n; j++) {
                            replies[answered][1u + j] =
                                (uint8_t)(mem[(mem[(d + 8) / 2] + j) / 2] >> (j & 1u) * 8u);
                        }
                        answered++;
                    }
                    if (((mem[(d + 4) / 2] & 7u) == 6u || (mem[(d + 4) / 2] & 7u) == 5u) &&
                        came_n + (int)n < 599 && (mem[(d + 2) / 2] & 0x7Fu) == (5u | 3u << 3)) {
                        came[came_n++] = (uint8_t)((mem[(d + 4) / 2] & 3u) | n << 3);
                        for (j = 0; j < n; j++) {
                            came[came_n++] =
                                (uint8_t)(mem[(mem[(d + 6) / 2] + j) / 2] >> (j & 1u) * 8u);
                        }
                    }
                    waiting = 0;
                    mem[(LINK + L_TX) / 2] = mem[d / 2];
                    mem[d / 2] |= 0x8000u;
                }
            }
            if (!waiting && asked < 8 && sim.heard % 7 == 6) {
                waiting = asks[asked][0] >> 1 != 49;
                deliver(3u, asks[asked++], 12, g);
                again = repeat;
                return g + 751.0;
            } /* DM1 */
            if (again) {
                again = 0;
                twice = 1;
                deliver(3u, asks[asked - 1], 12, g);
                twice = 0;
                return g + 751.0;
            } /* our ACK was lost */
            if (asked == 8 && piece < pieces && sim.heard % 7 == 6) {
                const uint8_t *q = to_send[piece++];
                llid = q[0];
                deliver(3u, q + 2, q[1], g);
                if (repeat) {
                    twice = 1;
                    again = 0;
                    piece--;
                    repeat = 0;
                } else if (twice) {
                    twice = 0;
                    repeat = 1;
                }
                llid = 3u;
                return g + 751.0;
            }
            if (big && asked == 8) { /* DH5 after DH5: five slots, then our answer in the sixth */
                static uint8_t body[340];
                unsigned d;
                big++;
                body[0] = (uint8_t)big;
                body[1] = (uint8_t)(big >> 8);
                llid = 1u;
                deliver(15u, body, 339, g);
                llid = 3u;
                (void)d;
                return g + 3251.0;
            }
            deliver(1u, asks[0], 0, g);
            return g + 751.0; /* POLL, and our answer in the next slot */
        }
    }
    return start + 1250.0 * (tries - 1u) + mem[(LINK + L_FINE) / 2] + len;
}
API void sim_start(uint32_t our, uint32_t theirs, double phase, double ppm, int every, double delay)
{
    static const uint8_t a[6] = {1, 2, 3, 4, 5, 6};
    memset(reg, 0, sizeof reg);
    memset(mem, 0, sizeof mem);
    memset(&sim, 0, sizeof sim);
    memset(&s, 0, sizeof s);
    t = 0;
    base = our;
    caller_clk = theirs;
    caller_t0 = phase;
    caller_rate = 1.0 + ppm * 1e-6;
    pend = 0;
    sim.every = every;
    running = -1;
    over = 0;
    searching = 0;
    found_n = 0;
    too_early = 0;
    hop_at = 0;
    deaf = 0;
    hop_was = 0;
    hop_to = 0;
    big = 0;
    came_n = 0;
    piece = 0;
    pieces = 0;
    llid = 3u;
    twice = 0;
    answer_only = 0;
    corrupt = 0;
    fault_at = 0;
    wedge = 0;
    irqs_off = 0;
    silent = 0;
    calling = 0;
    irq_delay = delay;
    frost_btc_start(a);
}
API void sim_set(int c, int q, int w, int f, int bad, int cor, int only)
{
    calling = c;
    silent = q;
    wedge = w;
    fault_at = f;
    sim.bad_parity = bad;
    corrupt = cor;
    answer_only = only;
}
/* Runs that many ms; the main loop's poll comes every `loop` us. */
API void sim_run(double ms, double loop)
{
    double end = t + ms * 1000.0;
    double mainloop = t + loop;
    double ends = 1e18;
    double irq = 1e18;
    static double kept_ends = 1e18;
    static double kept_irq = 1e18;
    static int busy;
    if (t == 0) {
        kept_irq = 1e18;
        kept_ends = 1e18;
        busy = 0;
    }
    ends = kept_ends;
    irq = kept_irq;
    while (t < end) {
        double slot_next = 625.0 * ((double)(uint64_t)(t / 625.0) + 1.0);
        double n = slot_next;
        if (ends < n) {
            n = ends;
        }
        if (irq < n) {
            n = irq;
        }
        if (mainloop < n) {
            n = mainloop;
        }
        t = n;
        if (t >= ends) {
            ends = 1e18;
            busy = 0;
            if (running >= 0) {
                mem[running / 2] = 0x11u;
            }
            running = -1;
            if (!wedge) {
                pend |= 1u << 14;
            }
        }
        if (busy && t == slot_next && mem[4u * (slot_at(t + 0.5) & 15u) / 2u] == 1u) {
            mem[4u * (slot_at(t + 0.5) & 15u) / 2u] = 0x21u;
            pend |= I_SKIPPED;
        }
        if (!busy && t == slot_next && (reg[CTRL / 4] & CTRL_ON)) {
            uint32_t e = 4u * (slot_at(t + 0.5) & 15u);
            if (mem[e / 2] == 1u && stuck) {
                pend |= I_SKIPPED;
            } else if (mem[e / 2] == 1u) {
                busy = 1;
                mem[e / 2] = 3u;
                running = (int)e;
                ends = window(e, t);
                if (ends < t) {
                    ends = t;
                }
            }
        }
        if (fault_at) {
            fault_at = 0;
            reg[WHY / 4] = 1u << 3;
            pend |= I_ERROR;
            ends = 1e18;
            busy = 0;
            running = -1;
        }
        if (!(reg[CTRL / 4] & CTRL_ON)) {
            if (busy) {
                stuck = 1;
            }
            busy = 0;
            running = -1;
            ends = 1e18;
        }
        if ((pend & reg[IRQ_ON / 4]) && irq > 1e17) {
            irq = t + irq_delay;
        }
        if (t >= irq) {
            irq = 1e18;
            sim.irq_calls++;
            frost_btc_irq();
        }
        if (t >= mainloop) {
            mainloop = t + loop;
            frost_btc_poll();
        }
        if (busy && ends > t + 1e8 && s.state == FROST_BTC_SCAN && mem[LINK / 2] == M_WAIT) {
            busy = 0;
            ends = 1e18;
            running = -1;
        }
    }
    kept_ends = ends;
    kept_irq = irq;
}
API unsigned sim_report(uint8_t *p, unsigned page)
{
    return frost_btc_report(p, 72, page);
}
API int sim_early(void)
{
    return sim.early;
}
API int sim_replies(uint8_t *p)
{
    memcpy(p, replies, sizeof replies);
    return answered;
}
API void sim_first(int turns)
{
    sim.first_after = turns;
}
API void sim_cipher(const uint8_t *k)
{
    frost_btc_cipher(k);
}
API void sim_piece(unsigned l, const uint8_t *p, unsigned n)
{
    to_send[pieces][0] = (uint8_t)l;
    to_send[pieces][1] = (uint8_t)n;
    memcpy(to_send[pieces++] + 2, p, n);
}
API int sim_came(uint8_t *p)
{
    memcpy(p, came, sizeof came);
    return came_n;
}
API void sim_hop(int fewer, unsigned slots) /* told now; those slots later, at an even one */
{
    static const uint8_t map[10] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0, 0xF0};
    uint32_t k;
    if (hop_at) {
        hop_was = hop_to;
    }
    grid(t, &k);
    hop_at = (k + slots) & CLK & ~1u;
    hop_to = fewer;
    frost_btc_channels(hop_at, fewer, map);
}
API void sim_shape(unsigned length, unsigned early)
{
    span = (uint8_t)length;
    opens = (uint8_t)early;
}
API void sim_search(int n)
{
    searching = n;
}
API int sim_found(uint8_t *p)
{
    memcpy(p, found, sizeof found);
    return (int)found_n;
}
API int sim_too_early(void)
{
    return too_early;
}
API void sim_classify(uint8_t *map, uint32_t ms)
{
    frost_btc_classify(map, ms);
}
API int sim_over(void)
{
    return over;
}
API int sim_deaf(void)
{
    return deaf;
}
API void sim_big(void)
{
    big = 1;
}
API void sim_repeat(int on)
{
    repeat = on;
}
API void sim_pair(void)
{
    frost_btc_pair(1);
}
API int sim_wrong_clock(void)
{
    return sim.wrong_clock;
}
API int sim_heard(void)
{
    return sim.heard;
}
API unsigned sim_mem(unsigned a)
{
    return mem[a / 2];
}
API unsigned sim_reg(unsigned a)
{
    return reg[a / 4];
}
API uint32_t sim_true_offset(void) /* the caller's slot minus ours, now */
{
    uint32_t k;
    double g = grid(t, &k);
    return (k - slot_at(g + 1e-6)) & CLK;
}
API void sim_stop(void)
{
    frost_btc_stop();
}
API void sim_again(void)
{
    static const uint8_t a[6] = {1, 2, 3, 4, 5, 6};
    frost_btc_start(a);
}
API void h_sync(uint32_t clk, uint32_t at, uint32_t f, uint32_t *o, uint32_t *p)
{
    frost_btc_sync(clk, at, f, o, p);
}
API unsigned h_widen(uint32_t gone, uint32_t *o, uint32_t *p)
{
    return frost_btc_widen(gone, o, p);
}
API void h_store(uint8_t n)
{
    uint8_t a[6] = {n, 2, 3, 4, 5, 6};
    uint8_t k[16];
    memset(k, n, 16);
    key_store(0, a, k);
}
API void h_delete(uint8_t n)
{
    uint8_t a[6] = {n, 2, 3, 4, 5, 6};
    key_delete(0, a);
}
API int h_find(uint8_t n)
{
    uint8_t a[6] = {n, 2, 3, 4, 5, 6};
    uint8_t k[16];
    return key_find(0, a, k) ? k[15] : 0;
}
API unsigned h_keys_get(uint8_t *p)
{
    return frost_btc_keys_get(p);
}
API void h_keys_put(const uint8_t *p)
{
    frost_btc_keys_put(p);
}
API void h_power_on(void)
{
    memset(&noise, 0, sizeof noise);
    memset(secret, 0, sizeof secret);
    cycles_set = 0;
}
API void h_stir(uint32_t cycles_later, uint32_t v)
{
    if (!cycles_set) {
        cycles_set = 1;
        set_cycles = 0;
    }
    set_cycles += cycles_later;
    frost_btc_stir(v);
}
API int h_random(uint8_t *p, unsigned n)
{
    return random_bytes(0, p, (uint8_t)n);
}
API uint32_t h_random_state(void)
{
    return frost_btc_random_state();
}
API void h_secret(uint8_t *p)
{
    memcpy(p, secret, 32);
}
API unsigned h_keys_held(void)
{
    return frost_btc_keys_held();
}
