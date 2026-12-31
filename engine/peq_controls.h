#ifndef FROST_PEQ_CONTROLS_H
#define FROST_PEQ_CONTROLS_H
#include <stdint.h>
#include "metadata.h"
#define FROST_PEQ_COARSE_START_HZ 1000
/* Shared metadata only. SHELVES 2 is Shelf/Bell/Shelf. The dual control
 * stores Q in hundredths (25..1000), or Shelf 0=LOW / 1=HIGH.
 * Changing roles reuses the stored value: a prior Q selects LOW, and a prior
 * shelf choice uses the neutral Q of 0.71 until Q is edited. */
static inline unsigned frost_peq_count(unsigned type)
{
    switch (type) {
    case FROST_PEQ1:
        return 1;
    case FROST_PEQ2:
        return 2;
    case FROST_PARAMETRIC_EQ:
        return 3;
    default:
        return 0;
    }
}
static inline unsigned frost_peq_band_is_shelf(unsigned shelves, unsigned band, unsigned count)
{
    return shelves >= count || (shelves >= 1u && band == 0u) ||
           (shelves >= 2u && band == count - 1u);
}

static inline unsigned frost_peq_is_shelf(unsigned shelves, unsigned band)
{
    return frost_peq_band_is_shelf(shelves, band, 3u);
}
static inline int frost_peq_control_value(unsigned shelves, unsigned p, int value, unsigned count)
{
    if (p && p % 3u == 1u) {
        if (frost_peq_band_is_shelf(shelves, (p - 1u) / 3u, count)) {
            return value == 1 ? 1 : 0;
        }
        if (value < 25) {
            return 71;
        }
    }
    return value;
}
#endif
