/* BLE register stand-ins: exercise the real bounded stop/resume adapter. */
#include <stdint.h>
enum { BLE_OFF, BLE_ADVERTISING, BLE_CONNECTED };
#define BLE 0u
#define BT 32u
static uint32_t regs[128];
#define R32(a) regs[(a) / 4u]
#define BIT_SET(a, mask, v) (R32(a) = (R32(a) & ~(mask)) | (v))
static struct {
    unsigned state;
    unsigned disconnects;
    unsigned last_reason;
    unsigned midi_notify;
    unsigned connects;
    unsigned interval;
    unsigned events;
    unsigned adv_restarts;
} ble;
static struct {
    unsigned pending;
    unsigned armed;
    unsigned slot;
} ev;
static struct {
    unsigned rxi;
} cn;
static unsigned frost_ble_ready;
static unsigned irq_on;
static unsigned core_calls;
static unsigned adv_calls;
static unsigned schedules;
static unsigned tx_calls;
static unsigned portq_head;
static unsigned portq_n;
static unsigned sxn;
static unsigned in_sx;
static unsigned oxn;
static unsigned ch_n;
static unsigned ch_status;
static uint8_t cccd[2];
static unsigned gp5_irq_global_state(void)
{
    return irq_on;
}
static void gp5_irq_global(int on)
{
    irq_on = (unsigned)on;
}
static void clear_entry(void)
{
    ev.armed = 0;
}
static void tx_reset(void)
{
    ++tx_calls;
}
static void core_setup(void)
{
    ++core_calls;
    R32(BLE + 0x0C) = 0x33A;
}
static void adv_setup(void)
{
    ++adv_calls;
}
static unsigned slot_now(void)
{
    return 42;
}
static void adv_schedule(unsigned slot)
{
    (void)slot;
    ++schedules;
    ev.pending = 1;
}
/* L2CAP stand-in: records what frost_ble_ask_interval sends on the signaling channel. */
static unsigned l2cap_calls;
static unsigned l2cap_cid;
static unsigned l2cap_len;
static uint8_t l2cap_last[16];
static void l2cap_send(unsigned cid, const uint8_t *p, unsigned n)
{
    unsigned i;
    ++l2cap_calls;
    l2cap_cid = cid;
    l2cap_len = n;
    for (i = 0; i < n && i < sizeof l2cap_last; ++i) {
        l2cap_last[i] = p[i];
    }
}
#include "firmware/controller/media_bluetooth.inc"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
API void init(unsigned ready, unsigned state, unsigned irq)
{
    unsigned i;
    for (i = 0; i < 64; ++i) {
        regs[i] = 0;
    }
    frost_ble_ready = ready;
    ble.state = state;
    irq_on = irq;
    ble.last_reason = 0;
    ble.disconnects = 0;
    cccd[1] = 1;
    cccd[0] = 1;
    ble.midi_notify = 1;
    tx_calls = 0;
    schedules = 0;
    adv_calls = 0;
    core_calls = 0;
    ev.pending = 1;
    ev.armed = 1;
    in_sx = 1;
    sxn = 1;
    portq_n = 1;
    portq_head = 1;
    R32(BLE) = 1u << 8;
    R32(BLE + 0x0C) = 0x33A;
    R32(BT + 0x0C) = 0x200;
}
API void enable(int on)
{
    gp5_bt_set_enabled(on);
}
/* Connection-interval request: a connection (count, and interval in 625 us slots as ble.c keeps it)
 * and one main-loop call at now ms. */
API void conn(unsigned state, unsigned connects, unsigned interval)
{
    ble.state = state;
    ble.connects = connects;
    ble.interval = interval;
}
API void ask(unsigned now)
{
    frost_ble_ask_interval(now);
}
API void l2cap_reset(void)
{
    unsigned i;
    l2cap_len = 0;
    l2cap_cid = 0;
    l2cap_calls = 0;
    for (i = 0; i < sizeof l2cap_last; ++i) {
        l2cap_last[i] = 0;
    }
}
API unsigned l2cap(unsigned i)
{
    if (i == 0) {
        return l2cap_calls;
    }
    if (i == 1) {
        return l2cap_cid;
    }
    if (i == 2) {
        return l2cap_len;
    }
    if (i - 3u < sizeof l2cap_last) {
        return l2cap_last[i - 3u];
    }
    return 0u;
}
API unsigned asked(void)
{
    return frost_ble_upd_asked;
}
/* The central's 0x13 answer as ble.c's patched l2cap_rx keeps it: 0x80 accepted, 0x81 rejected. */
API void answer(unsigned r)
{
    frost_ble_upd_result = (uint8_t)r;
}
API unsigned retried(void)
{
    return frost_ble_upd_retry;
}
/* conn_start's reset: a half-filled reply, SysEx and channel message from the last connection, then
 * the call. */
API void stale(void)
{
    oxn = 7;
    sxn = 2;
    in_sx = 1;
    ch_n = 1;
    ch_status = 0xB0;
    portq_n = 3;
    cccd[0] = 1;
    ble.midi_notify = 1;
}
API int no_answer(const uint8_t *m, unsigned n)
{
    return frost_ble_no_answer(m, n);
}
API void fresh(void)
{
    frost_ble_conn_fresh();
}
API unsigned parser(unsigned i)
{
    unsigned v[] = {oxn, sxn, in_sx, ch_n, ch_status, portq_n, cccd[0], ble.midi_notify};
    return i < 8u ? v[i] : 0;
}
API unsigned get(unsigned i)
{
    unsigned v[] = {ble.state,
                    ble.disconnects,
                    ble.last_reason,
                    irq_on,
                    core_calls,
                    adv_calls,
                    schedules,
                    tx_calls,
                    portq_head | portq_n | sxn | in_sx | cccd[0] | cccd[1] | ble.midi_notify,
                    ev.pending,
                    ev.armed,
                    R32(BLE),
                    R32(BLE + 0x0C),
                    R32(BT + 0x0C)};
    return i < sizeof(v) / sizeof(v[0]) ? v[i] : 0;
}
