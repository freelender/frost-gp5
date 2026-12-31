#ifndef FROST_GLOBAL_WIRE_H
#define FROST_GLOBAL_WIRE_H
#include "slot_wire.h"
/* Global audio settings, controller -> DSP (stage 2b, docs/User%20Guide.md).
 * Request (28 bytes) [u16 cmd][u16 len] version 1, token, op (GET 0 / SET 1),
 * input gain in tenths of a dB (-200..200, signed), cabinet override (0/1),
 * output flags: bit 0 stereo, bit 1 volatile global processing bypass,
 * bit 2 balanced mono output (right output is the mono signal inverted;
 * bit 0 stays 0 then, so the chain runs mono), bit 3 USB recording WET+DRY
 * (left = the effects in mono, right = the guitar before INPUT and the effects).
 * Reply (32 bytes): version, token, status, input gain (tenths of dB), cabinet
 * override in effect (0/1), output mode, override change pending (0/1).
 * Cabinet override bypasses every IR block through the chain's silent route
 * fade; a SET while a route change runs answers BUSY (retry later). Output
 * mode is stored and reported; every effect is mono today, so mono and stereo
 * output the same signal on both outputs. */
/* Independent global output EQ: same 28/32-byte frame sizes. Request v1,
 * token, GET/SET, signed whole-dB BASS/MIDDLE/TREBLE (-12..12).
 * Version 2 replaces each gain word with a packed band, keeping frame
 * sizes unchanged. Version 3 adds three signed tenths-of-a-dB gains in
 * request bytes 13–15 and reply bytes 28–30. The low operation byte and
 * the v2 band words retain their layout. */
#define FROST_GLOBAL_EQ_COMMAND 0x7f50u
#define FROST_GLOBAL_EQ_MIN (-12)
#define FROST_GLOBAL_EQ_MAX 12
#define FROST_GLOBAL_EQ_GAIN_MIN (-120)
#define FROST_GLOBAL_EQ_GAIN_MAX 120
#define FROST_GLOBAL_EQ_VERSION 3u
enum { FROST_GLOBAL_EQ_BELL, FROST_GLOBAL_EQ_LOW, FROST_GLOBAL_EQ_HIGH };
typedef struct {
    uint16_t hz;
    uint16_t q;
    int8_t gain_ddb;
    uint8_t shape;
} FrostGlobalEqBand;

static inline FrostGlobalEqBand frost_global_eq_default(unsigned i)
{
    static const uint16_t hz[] = {250, 791, 2500};
    static const uint8_t shape[] = {
        FROST_GLOBAL_EQ_LOW, FROST_GLOBAL_EQ_BELL, FROST_GLOBAL_EQ_HIGH};
    FrostGlobalEqBand band = {hz[i], 71, 0, shape[i]};
    return band;
}

/* Bits 0–14 Hz, 15–24 Q × 100, 25–29 gain + 12, 30–31 shape. */
static inline uint32_t frost_global_eq_pack(FrostGlobalEqBand band)
{
    return (uint32_t)band.hz | ((uint32_t)band.q << 15) |
           ((uint32_t)(band.gain_ddb / 10 - FROST_GLOBAL_EQ_MIN) << 25) |
           ((uint32_t)band.shape << 30);
}
static inline int frost_global_eq_unpack(uint32_t word, FrostGlobalEqBand *out)
{
    const int db = (int)((word >> 25) & 31u) + FROST_GLOBAL_EQ_MIN;
    if (db > FROST_GLOBAL_EQ_MAX) {
        return 0;
    }
    FrostGlobalEqBand band = {(uint16_t)(word & 32767u),
                              (uint16_t)((word >> 15) & 1023u),
                              (int8_t)(db * 10),
                              (uint8_t)(word >> 30)};
    if (band.hz < 20u || band.hz > 18000u || band.q < 25u || band.q > 1000u ||
        band.shape > FROST_GLOBAL_EQ_HIGH) {
        return 0;
    }
    *out = band;
    return 1;
}
static inline int frost_global_eq_gain_valid(int gain)
{
    return gain >= FROST_GLOBAL_EQ_GAIN_MIN && gain <= FROST_GLOBAL_EQ_GAIN_MAX;
}
#define FROST_GLOBAL_COMMAND 0x7f4au
#define FROST_GLOBAL_REQUEST_BYTES 28u
#define FROST_GLOBAL_REPLY_BYTES 32u
#define FROST_GLOBAL_GAIN_MIN (-200)
#define FROST_GLOBAL_GAIN_MAX 200
#define FROST_GLOBAL_BYPASS 2u
#define FROST_GLOBAL_BALANCED 4u
#define FROST_GLOBAL_USB_DRY 8u
#define FROST_GLOBAL_FLAGS 15u
enum { FROST_GLOBAL_GET, FROST_GLOBAL_SET };
#endif
