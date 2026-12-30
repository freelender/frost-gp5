#ifndef FROST_LINE_WIRE_H
#define FROST_LINE_WIRE_H
#include "slot_wire.h"
#define FROST_LINE_COMMAND 0x7f3bu
#define FROST_LINE_CAP_Q16 65536u /* Unity at full VOL; final PCM conversion bounds output. */
enum { FROST_LINE_NUMERIC=1,FROST_LINE_RAIL=2,FROST_LINE_LEVEL=4,
       FROST_LINE_ROUTE=8,FROST_LINE_LATE=16,FROST_LINE_INVALID=32 };
/* Read v1/v2 retain their 48/64-byte replies. Read v3 adds the first invalid
 * post-chain sample (wet, side, L/R bits and side-used). No write command. */
#endif
