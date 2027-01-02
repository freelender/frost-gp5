#include "slot_protocol_host.c"
API float input_sample(int32_t q)
{
    return frost_input_sample(&frost_input_meter, q);
}
API void input_inplace(uint8_t *p, unsigned n)
{
    frost_input_read(&frost_input_meter, frost_bench_mute, p, n, p);
}
API void input_counts(uint32_t n)
{
    frost_input_meter.nonzero = n;
    frost_input_meter.rails = n;
    frost_input_meter.frames = n;
}
API void input_empty(void)
{
    unsigned types[FROST_SLOT_COUNT];
    unsigned i;
    for (i = 0; i < FROST_SLOT_COUNT; ++i) {
        types[i] = 255;
    }
    (void)frost_chain_configure(&frost_chain, types, FROST_SLOT_COUNT);
}
API unsigned input_audio(const int32_t *p, unsigned blocks)
{
    int32_t left[64];
    int32_t right[64];
    unsigned i;
    unsigned b;
    unsigned before = reply_count;
    for (b = 0; b < blocks; ++b) {
        fw_process(p, left, right);
        for (i = 0; i < 64; ++i) {
            if (left[i] || right[i]) {
                return 0;
            }
        }
    }
    return before == reply_count && frost_bench_mute;
}
