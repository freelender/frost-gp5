/* BASSEQ as firmware up to 0.5.1 played it, for tests/test_basseq.py. */
#include "../effects/common/frost_dsp.c"
#include "../effects/basseq/basseq.c"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
API void basseq_before(const float *x, float *y, unsigned n, const float *p)
{
    static FrostBassEq s;
    frost_basseq_reset(&s);
    for (; n >= 64u; n -= 64u) {
        frost_basseq_block(&s, x, y, 64u, p, 0);
        x += 64;
        y += 64;
    }
    if (n) {
        frost_basseq_block(&s, x, y, n, p, 0);
    }
}
