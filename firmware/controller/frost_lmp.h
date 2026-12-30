#ifndef FROST_LMP_H
#define FROST_LMP_H
/*
 * Link manager (LMP) of the pedal's own BR/EDR Bluetooth stack, Peripheral side,
 * with Secure Simple Pairing "Just Works" on P-192. Written from the public Bluetooth
 * Core Specification v5.4: Vol 2 Part C (LMP), Part H (security), Vol 1 Part F (error
 * codes). The radio and baseband are below this layer; L2CAP, SDP, AVDTP and A2DP
 * are above it and are not part of this file.
 *
 * What it does
 *  - One link, which the phone or computer starts (it is the Central). Answers version,
 *    features (pages 0-2), host connection, setup complete, name ("Frost Audio" by
 *    default), detach, supervision timeout, clock offset, timing accuracy, AFH channel
 *    map, max slots, QoS poll interval and power control. Role switch, SCO/eSCO,
 *    hold/sniff, paging scheme, EDR packet tables, test mode and unknown PDUs are
 *    refused with the error code the specification gives (Part C 2.5).
 *  - Declares only what exists: 3/5-slot basic rate packets, encryption, timing
 *    accuracy, AFH capable Peripheral, Secure Simple Pairing (controller and host),
 *    encapsulated PDUs and extended features. EDR (2 Mb/s) only when asked for (cfg.edr), no Secure
 * Connections.
 *  - Secure Simple Pairing as the responder with IO capability NoInputNoOutput
 *    (Numeric Comparison without a display = Just Works), P-192 only. The received
 *    public key is checked on the curve; a new key pair is made for every pairing.
 *    Pairing is accepted only while frost_lmp_allow_pairing() says so.
 *  - Legacy authentication with E1 in both directions: it answers the Central's
 *    LMP_AU_RAND and checks the Central once with its own (mutual authentication).
 *    A missing key is answered with "PIN or Key Missing".
 *  - Encryption setup: mode, key size (refuses fewer than min_key_size octets, never
 *    below 7) and K_enc = E3(link key, EN_RAND, ACO). The radio encrypts packets: the
 *    set_encryption callback says when to start or stop and with which key, key size,
 *    Central address and clock. The key-size reduction (K_session) is part of E0 and
 *    belongs to the radio.
 *  - Secure Connections (P-256, AES-CCM, h3/h4/h5) are not implemented: the curve id in
 *    frost_ecc_job, the feature page 2 and the encapsulated minor type 2 are where they
 *    would go; today minor type 2 is refused with "Unsupported LMP Parameter Value".
 *
 * Rules
 *  - No registers, no heap, no floating point, no recursion. All state is in
 *    frost_lmp (about 1.2 KB on a 32-bit build).
 *  - frost_lmp_rx(), frost_lmp_acked(), frost_lmp_link_up() and frost_lmp_link_down()
 *    may be called from an interrupt: they only copy into a single-producer queue. Call
 *    them from one interrupt (or with interrupts masked), never from two at once.
 *    Everything else happens in frost_lmp_poll(), called from the main loop, which does
 *    at most one queued input, a few output retries and one bounded slice of
 *    elliptic-curve work per call (cfg.ecc_limit 32-bit multiplications, see
 *    frost_ssp.h). Hash and SAFER+ calls are short and multiply-free.
 *  - The 30 s LMP response timeout (Part C 2.4.1) runs while a transaction waits for the
 *    other side; on expiry the transaction ends and the link is detached with
 *    "LMP Response Timeout". Transaction collisions follow Part C 2.5.1: as Peripheral
 *    the pedal completes the Central's procedure and retries its own later.
 *  - Keys are never printed or logged; they are wiped from RAM when a pairing or a link
 *    ends.
 *
 * Byte order: PDUs are the bytes of the LMP payload body, opcode first, transaction ID
 * in bit 0 of the first byte. Device addresses are the 6 octets of BD_ADDR, least
 * significant first, as they go over the air. Link keys and K_enc are octet arrays as
 * Part H indexes them (octet 0 first).
 */
#include <stdint.h>
#include "frost_ssp.h"

#define FROST_LMP_MAX_PDU 17
#define FROST_LMP_RX_SLOTS 8 /* power of two */
#define FROST_LMP_TX_SLOTS 6
#define FROST_LMP_RESPONSE_TIMEOUT_MS 30000u

/* Error codes used here (Vol 1 Part F) */
enum {
    FROST_ERR_AUTH_FAILURE = 0x05,
    FROST_ERR_KEY_MISSING = 0x06,
    FROST_ERR_REMOTE_USER_TERMINATED = 0x13,
    FROST_ERR_LOCAL_HOST_TERMINATED = 0x16,
    FROST_ERR_REPEATED_ATTEMPTS = 0x17,
    FROST_ERR_PAIRING_NOT_ALLOWED = 0x18,
    FROST_ERR_UNKNOWN_LMP_PDU = 0x19,
    FROST_ERR_UNSUPPORTED_FEATURE = 0x1A,
    FROST_ERR_INVALID_PARAMETERS = 0x1E,
    FROST_ERR_UNSUPPORTED_PARAMETER = 0x20,
    FROST_ERR_RESPONSE_TIMEOUT = 0x22,
    FROST_ERR_TRANSACTION_COLLISION = 0x23,
    FROST_ERR_PDU_NOT_ALLOWED = 0x24,
    FROST_ERR_ENCRYPTION_MODE = 0x25,
    FROST_ERR_LINK_KEY_CANNOT_CHANGE = 0x26,
    FROST_ERR_UNIT_KEY = 0x29,
    FROST_ERR_DIFFERENT_COLLISION = 0x2A
};

/* What frost_lmp_ops.event reports. value is given in brackets. */
enum {
    FROST_LMP_EV_LINK_UP = 1,         /* link started */
    FROST_LMP_EV_CONNECTED,           /* host connection accepted and both setup complete */
    FROST_LMP_EV_PAIRING_STARTED,     /* [Central's authentication requirements] */
    FROST_LMP_EV_PAIRED,              /* [1 stored, 0 not bonding: key kept for this link only] */
    FROST_LMP_EV_PAIRING_FAILED,      /* [error code] */
    FROST_LMP_EV_AUTH_ANSWERED,       /* the Central challenged the pedal and got an answer */
    FROST_LMP_EV_KEY_MISSING,         /* the Central challenged the pedal and it has no key */
    FROST_LMP_EV_CENTRAL_VERIFIED,    /* the Central answered the pedal's challenge correctly */
    FROST_LMP_EV_CENTRAL_KEY_MISSING, /* the Central has no key: the pedal's key was deleted */
    FROST_LMP_EV_AUTH_FAILED,         /* the Central answered wrongly: link detached */
    FROST_LMP_EV_ENCRYPTION_ON,       /* [key size in octets] */
    FROST_LMP_EV_ENCRYPTION_OFF,
    FROST_LMP_EV_SUPERVISION_TIMEOUT, /* [slots, 0 = infinite] */
    FROST_LMP_EV_MAX_SLOTS_TX,        /* [slots the pedal may now use] */
    FROST_LMP_EV_MAX_SLOTS_RX,        /* [slots the Central may now use] */
    FROST_LMP_EV_POLL_INTERVAL,       /* [slots] */
    FROST_LMP_EV_DETACHED,            /* [error code] the Central sent LMP_DETACH */
    FROST_LMP_EV_DROP_LINK,           /* [error code] the radio should end the link now */
    FROST_LMP_EV_LINK_DOWN,           /* link ended (after frost_lmp_link_down) */
    FROST_LMP_EV_QUEUE_OVERFLOW,      /* an input was lost because the queue was full */
    FROST_LMP_EV_PACKET_TABLE,        /* [0: 1 Mb/s, 1: 2 Mb/s packets from now on] */
    FROST_LMP_EV_RATE_ASKED,          /* [LMP_preferred_rate's value] sent */
    FROST_LMP_EV_LOUDER,              /* the first LMP_incr_power_req of the link went out */
    FROST_LMP_EV_LOUDEST              /* [how many it took] the Central is at its greatest power */
};

typedef struct {
    uint8_t on;
    uint8_t key_size;        /* negotiated L, octets */
    uint8_t key[16];         /* K_enc from E3, octet 0 first (zero when off) */
    uint8_t central_addr[6]; /* the address E0 uses */
    uint32_t central_clock;  /* Central clock (CLK, 312.5 us ticks) estimated at the
                                switch, from link_up and elapsed time. E0 itself
                                takes CLK26-1 of each packet from the radio. */
} frost_lmp_crypt;

typedef struct {
    /* Send one PDU. Return 1 when queued for the radio, 0 for "not now": it is offered
     * again on a later poll, in order. */
    int (*send)(void *ctx, const uint8_t *pdu, uint8_t len);
    void (*set_encryption)(void *ctx, const frost_lmp_crypt *c);
    /* AFH: apply mode (0 off, 1 on) and the 79-channel map (bit n of byte n/8 = channel
     * n used) at Central clock instant (CLK, even). */
    void (*set_afh)(void *ctx, uint32_t instant, uint8_t mode, const uint8_t map[10]);
    /* Optional: how the pedal hears the channels, 2 bits for each two (0 unknown, 1 good, 3 bad;
     * Part C 5.1), for a Central that asks to be told. Asked again every so often; NULL: the
     * feature isn't declared. */
    void (*classify)(void *ctx, uint8_t map[10]);
    /* The Central's data comes in the other packet types from now on: 0 1 Mb/s, 1 EDR (Part
     * C 4.1.11). NULL: no EDR. */
    void (*set_packet_table)(void *ctx, uint8_t table);
    /* Link key store. find returns 1 and fills key when there is one. */
    int (*key_find)(void *ctx, const uint8_t addr[6], uint8_t key[16]);
    void (*key_store)(void *ctx, const uint8_t addr[6], const uint8_t key[16]);
    void (*key_delete)(void *ctx, const uint8_t addr[6]);
    /* Cryptographically good random bytes: 1. 0 or NULL: none now; a pairing is refused, the
     * pedal's own challenge waits. */
    int (*random)(void *ctx, uint8_t *out, uint8_t n);
    void (*event)(void *ctx, int event, uint32_t value);
    void *ctx;
} frost_lmp_ops;

typedef struct {
    uint8_t local_addr[6];
    const char *name; /* UTF-8, up to 248 octets; NULL = "Frost Audio" */
    uint8_t version;  /* LMP version (Assigned Numbers); 0 = 0x04, 2.1 + EDR */
    uint16_t company; /* 0 = 0xFFFF ("no valid number") */
    uint16_t subversion;
    uint8_t drift_ppm; /* 0 = worst case 250 ppm and 10 us */
    uint8_t jitter_us;
    uint8_t max_slots; /* 1, 3 or 5; 0 = 5. Also sets the 3/5-slot feature bits */
    /* what the Central is asked to send (LMP_preferred_rate, Part C 4.1.7): bit 0 no FEC, bits 1
     * and 2: 3 = 5-slot packets; 0: it isn't asked */
    uint8_t rate;
    uint8_t edr;          /* 1: take 2 Mb/s packets, if set_packet_table is there */
    uint8_t min_key_size; /* 7..16; 0 = 7 */
    uint32_t ecc_limit;   /* 32-bit multiplications per poll; 0 = 36 */
} frost_lmp_config;

typedef struct {
    volatile uint8_t head;
    volatile uint8_t tail;
    struct {
        uint8_t kind;
        uint8_t len;
        uint8_t data[FROST_LMP_MAX_PDU];
    } slot[FROST_LMP_RX_SLOTS];
} frost_lmp_rxq;

typedef struct {
    frost_lmp_config cfg;
    frost_lmp_ops ops;
    frost_lmp_rxq rxq;
    volatile uint8_t overflow;
    uint32_t now;
    uint32_t up_ms;
    uint32_t last_rx;
    uint32_t backoff_until;
    uint32_t backoff_mark;
    uint32_t central_clock;
    /* link: kept or set again when a link starts */
    uint8_t peer[6];
    uint8_t clock_offset_lo;
    uint8_t clock_offset_hi;
    uint8_t allow_pairing;
    uint8_t drop_reason;
    uint8_t backoff_fails;
    uint8_t backoff_peer[6];
    uint8_t max_slots_tx;
    uint8_t max_slots_rx;
    uint8_t own_auth_tid;
    uint16_t poll_slots;
    uint8_t enc_tid;
    uint8_t ssp_tid;
    uint8_t ssp_tid_payload;
    uint8_t ssp_bond;
    uint8_t io_peer[3];
    uint8_t io_own[3];
    /* From here to the end: cleared when a link starts or ends */
    uint32_t wait_deadline;
    uint32_t drop_at;
    uint8_t tx_head;
    uint8_t tx_count;
    uint8_t tx_len[FROST_LMP_TX_SLOTS];
    uint8_t tx[FROST_LMP_TX_SLOTS][FROST_LMP_MAX_PDU];
    uint8_t up;
    uint8_t flags;
    uint8_t peer_features[8];
    /* more power wanted; the Central has no more; asked so far; not before */
    uint8_t louder;
    uint8_t loudest;
    uint16_t louder_n;
    uint32_t louder_ms;
    uint8_t rate_due;
    uint32_t rate_ms; /* the preferred rate is to be sent, from then on */
    uint8_t class_on;
    uint8_t class_sent[10];
    uint32_t class_ms; /* the reports of the channels the Central asked for */
    uint32_t class_every;
    /* keys and authentication */
    uint8_t key[16];
    uint8_t aco[12];
    uint8_t au_rand[16];
    uint8_t sres[4];
    uint8_t key_state;
    uint8_t own_auth;
    uint8_t own_auth_tries;
    /* encryption */
    uint8_t enc;
    uint8_t key_size;
    uint8_t pending_size;
    /* Secure Simple Pairing. From ssp to the end: cleared when a pairing ends too */
    uint8_t ssp;
    uint8_t encap_count;
    uint8_t ecc_task;
    uint8_t na[16];
    uint8_t nb[16];
    uint8_t priv[24];
    uint8_t pk_own[48];
    uint8_t pk_peer[48];
    uint8_t dhkey[24];
    uint8_t held[FROST_LMP_MAX_PDU];
    uint8_t held_len;
    frost_ecc_job ecc;
    frost_p192_check check;
} frost_lmp;

void frost_lmp_init(frost_lmp *l, const frost_lmp_config *cfg, const frost_lmp_ops *ops);
/* Interrupt-safe inputs */
int frost_lmp_link_up(frost_lmp *l,
                      const uint8_t peer[6],
                      uint32_t central_clock,
                      uint16_t clock_offset);
int frost_lmp_link_down(frost_lmp *l, uint8_t reason);
int frost_lmp_rx(frost_lmp *l, const uint8_t *pdu, uint8_t len);
int frost_lmp_acked(frost_lmp *l, const uint8_t *pdu, uint8_t len);
/* Main loop */
void frost_lmp_poll(frost_lmp *l, uint32_t now_ms);
void frost_lmp_allow_pairing(frost_lmp *l, int allow);
void frost_lmp_prefer(frost_lmp *l, uint8_t rate); /* another preferred rate, now */
/* The Central should send with more power (wanted 1), or is heard well enough (0). A phone sends
 * quietly until it is asked (Part C 4.1.3): one step a request, until it says it has no more. */
void frost_lmp_louder(frost_lmp *l, int wanted);
void frost_lmp_disconnect(frost_lmp *l, uint8_t reason);
/* 1 when the queue, the outputs and the pairing work are all idle */
int frost_lmp_idle(const frost_lmp *l);
#endif
