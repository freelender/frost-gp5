/* BLE packets longer than 27 bytes (Core Specification Vol 6 Part B, 4.5.10 and 5.1.9: data length
 * update) and the bigger ATT_MTU that goes with them, for ble.c in a --ble-beside image. A 64-byte
 * answer to the editor is 141 bytes of BLE-MIDI: nine packets of 27 bytes over three connection
 * events; here one packet in one event, and about half the air. Pure C without registers:
 * tests/test_frost_ble_long.py runs it on the PC. */
#ifndef FROST_BLE_LONG_H
#define FROST_BLE_LONG_H
#include <stdint.h>
#define FROST_BLE_MTU 152u /* 149 bytes a notification: the longest answer is 141 */
#define FROST_BLE_PDU                                                                              \
    (FROST_BLE_MTU + 4u) /* with the L2CAP header, whole in one packet: 1.36 ms                    \
                          */
#define FROST_BLE_AIR(n)                                                                           \
    (((n) + 14u) * 8u)      /* us of a packet of n bytes at 1 Mb/s, room for a MIC */
#define FROST_BLE_RING 928u /* bytes waiting to be sent: 32 short packets */

typedef struct {
    uint8_t ring[FROST_BLE_RING];
    uint16_t head, used, n; /* packets as length, LLID, bytes */
    uint16_t pdu, mtu;      /* what this connection takes: 27.., 23.. */
    uint8_t in[FROST_BLE_PDU];
    uint16_t got, want; /* an L2CAP message in pieces */
} frost_ble_long;

static inline void frost_ble_long_reset(frost_ble_long *q)
{
    q->head = q->used = q->n = 0;
    q->pdu = 27;
    q->mtu = 23;
    q->got = q->want = 0;
}
static inline unsigned frost_ble_long_at(const frost_ble_long *q, unsigned k)
{
    return q->ring[(q->head + k) % FROST_BLE_RING];
}
static inline void frost_ble_long_put(frost_ble_long *q, uint8_t v)
{
    q->ring[(q->head + q->used++) % FROST_BLE_RING] = v;
}
/* One packet at the end; 0: no room for it. */
static inline int
frost_ble_long_add(frost_ble_long *q, uint8_t llid, const uint8_t *d, unsigned len)
{
    unsigned k;
    if (len > FROST_BLE_PDU || q->used + len + 2u > FROST_BLE_RING) {
        return 0;
    }
    frost_ble_long_put(q, (uint8_t)len);
    frost_ble_long_put(q, llid);
    for (k = 0; k < len; k++) {
        frost_ble_long_put(q, d[k]);
    }
    q->n++;
    return 1;
}
/* An L2CAP message, in as many packets as the connection needs: all of it or, without room,
 * nothing. */
static inline int
frost_ble_long_message(frost_ble_long *q, uint16_t cid, const uint8_t *d, unsigned len)
{
    uint8_t head[4] = {(uint8_t)len, (uint8_t)(len >> 8), (uint8_t)cid, (uint8_t)(cid >> 8)};
    unsigned all = len + 4u;
    unsigned parts = (all + q->pdu - 1u) / q->pdu;
    unsigned at = 0;
    unsigned k;
    if (len > FROST_BLE_MTU || q->used + all + 2u * parts > FROST_BLE_RING) {
        return 0;
    }
    while (at < all) {
        unsigned n = all - at < q->pdu ? all - at : q->pdu;
        frost_ble_long_put(q, (uint8_t)n);
        frost_ble_long_put(q, at ? 1u : 2u);
        for (k = 0; k < n; k++, at++) {
            frost_ble_long_put(q, at < 4u ? head[at] : d[at - 4u]);
        }
        q->n++;
    }
    return 1;
}
static inline void frost_ble_long_drop(frost_ble_long *q) /* the first one, sent */
{
    unsigned n = frost_ble_long_at(q, 0) + 2u;
    q->head = (uint16_t)((q->head + n) % FROST_BLE_RING);
    q->used = (uint16_t)(q->used - n);
    q->n--;
}
/* A long packet goes alone: with a second one the event would last past the slots it claimed
 * (frost_bt_share.h). busy: the send buffers in use, alone: a long one is among them. */
static inline int frost_ble_long_next(const frost_ble_long *q, unsigned busy, int alone)
{
    return q->n && !(busy && (alone || frost_ble_long_at(q, 0) > 27u));
}
/* LL_LENGTH_REQ (9 bytes) -> LL_LENGTH_RSP: we send up to FROST_BLE_PDU and still take 27. */
static inline void frost_ble_long_length(frost_ble_long *q, const uint8_t *p, uint8_t r[9])
{
    unsigned n = p[1] | (unsigned)p[2] << 8;
    unsigned us = p[3] | (unsigned)p[4] << 8;
    unsigned fit = us / 8u;
    fit = fit > 14u ? fit - 14u : 0u;
    if (n > fit) {
        n = fit;
    }
    if (n > FROST_BLE_PDU) {
        n = FROST_BLE_PDU;
    }
    q->pdu = (uint16_t)(n < 27u ? 27u : n);
    r[0] = 0x15;
    r[1] = 27;
    r[2] = 0;
    r[3] = 0x48;
    r[4] = 0x01; /* 27 bytes, 328 us */
    r[5] = (uint8_t)FROST_BLE_PDU;
    r[6] = 0;
    r[7] = (uint8_t)FROST_BLE_AIR(FROST_BLE_PDU);
    r[8] = (uint8_t)(FROST_BLE_AIR(FROST_BLE_PDU) >> 8);
}
static inline unsigned frost_ble_long_mtu(frost_ble_long *q, unsigned theirs)
{
    q->mtu = (uint16_t)(theirs < 23u ? 23u : theirs > FROST_BLE_MTU ? FROST_BLE_MTU : theirs);
    return FROST_BLE_MTU;
}
/* The most a notification's value may hold. */
static inline unsigned frost_ble_long_value(const frost_ble_long *q)
{
    return q->mtu - 3u;
}
/* A received data packet: the whole L2CAP message once it is there (its length in *n), else 0. */
static inline const uint8_t *
frost_ble_long_in(frost_ble_long *q, unsigned llid, const uint8_t *p, unsigned len, unsigned *n)
{
    unsigned k;
    if (llid == 2u) {
        q->got = q->want = 0;
        if (len < 4u) {
            return 0;
        }
        k = (p[0] | (unsigned)p[1] << 8) + 4u;
        if (k <= len) {
            *n = len;
            return p;
        }
        if (k > sizeof q->in) {
            return 0;
        }
        q->want = (uint16_t)k;
    } else if (llid != 1u || !q->want) {
        return 0;
    }
    if (q->got + len > q->want) {
        q->got = q->want = 0;
        return 0;
    }
    for (k = 0; k < len; k++) {
        q->in[q->got++] = p[k];
    }
    if (q->got < q->want) {
        return 0;
    }
    *n = q->want;
    q->got = q->want = 0;
    return q->in;
}
#endif
