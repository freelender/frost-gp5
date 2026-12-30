#include "../firmware/controller/frost_ble_long.h"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
static frost_ble_long q;
API void reset(void)
{
    frost_ble_long_reset(&q);
}
API int add(int llid, const uint8_t *d, unsigned n)
{
    return frost_ble_long_add(&q, (uint8_t)llid, d, n);
}
API int message(int cid, const uint8_t *d, unsigned n)
{
    return frost_ble_long_message(&q, (uint16_t)cid, d, n);
}
API int next(unsigned busy, int alone)
{
    return frost_ble_long_next(&q, busy, alone);
}
API int take(uint8_t *out) /* the first packet: LLID, bytes; its length + 1 */
{
    unsigned k;
    unsigned n;
    if (!q.n) {
        return 0;
    }
    n = frost_ble_long_at(&q, 0);
    for (k = 0; k <= n; k++) {
        out[k] = (uint8_t)frost_ble_long_at(&q, 1u + k);
    }
    frost_ble_long_drop(&q);
    return (int)n + 1;
}
API void length(const uint8_t *p, uint8_t *r)
{
    frost_ble_long_length(&q, p, r);
}
API unsigned mtu(unsigned v)
{
    return frost_ble_long_mtu(&q, v);
}
API unsigned value(void)
{
    return frost_ble_long_value(&q);
}
API unsigned pdu(void)
{
    return q.pdu;
}
API unsigned used(void)
{
    return q.used;
}
API int in(unsigned llid, const uint8_t *p, unsigned n, uint8_t *out)
{
    unsigned k;
    unsigned m;
    const uint8_t *r = frost_ble_long_in(&q, llid, p, n, &m);
    if (!r) {
        return 0;
    }
    for (k = 0; k < m; k++) {
        out[k] = r[k];
    }
    return (int)m;
}
