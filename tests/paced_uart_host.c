#include <stdint.h>
#if defined(_WIN32)
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
static uint8_t captured[404];
static uint64_t micro;
static uint64_t base;
static uint32_t starts[51];
static uint32_t begin_us[51];
static uint32_t end_us[51];
static uint32_t phase;
static unsigned captured_n;
static unsigned calls;
static unsigned sizes[51];
static unsigned fail_call;
static unsigned want_active;
static uint32_t gp5_ms(void)
{
    uint32_t value = (uint32_t)(micro / 1000u);
    micro += 37;
    return value;
}
static uint32_t gp5_uart0_send(const uint8_t *p, uint32_t n, uint32_t timeout)
{
    unsigned i;
    (void)timeout;
    if (calls < 51) {
        starts[calls] = (uint32_t)(micro / 1000u);
        begin_us[calls] = (uint32_t)(micro - base);
        sizes[calls] = n;
    }
    ++calls;
    if (fail_call && calls == fail_call) {
        return 0;
    }
    for (i = 0; i < n && captured_n < 404; ++i) {
        captured[captured_n++] = p[i];
    }
    micro += n * 22u;
    end_us[calls - 1] = (uint32_t)(micro - base);
    return n;
}
API unsigned paced_send(unsigned len, uint32_t start, unsigned fail)
{
    uint8_t tx[404];
    unsigned i;
    if (len > 404) {
        return 0;
    }
    for (i = 0; i < len; ++i) {
        tx[i] = (uint8_t)(i * 37u + 11u);
    }
    calls = 0;
    captured_n = 0;
    fail_call = fail;
    micro = (uint64_t)start * 1000u + phase;
    base = micro;
    want_active = 1;
#include "../firmware/controller/paced_uart.inc"
    return len;
}
API void paced_phase(unsigned n)
{
    phase = n % 1000u;
}
API unsigned paced_value(unsigned field, unsigned i)
{
    switch (field) {
    case 0:
        return calls;
    case 1:
        return captured_n;
    case 2:
        return want_active;
    case 3:
        return i < 51 ? sizes[i] : 0;
    case 4:
        return i < 404 ? captured[i] : 0;
    case 5:
        return i < 51 ? starts[i] : 0;
    case 7:
        return i < 51 ? begin_us[i] : 0;
    case 8:
        return i < 51 ? end_us[i] : 0;
    default:
        return (uint32_t)(micro / 1000u);
    }
}
