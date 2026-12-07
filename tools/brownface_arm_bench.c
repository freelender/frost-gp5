/* ARM Cortex-M4 instruction-count bench: BRTREM (effects/brownface) against H-TREM (effects/extras).
 * BRTREM runs through its settled block entry on 64-sample blocks, H-TREM (which has only a
 * sample entry) through 64 sample calls (tools/brownface_arm_bench.py runs it in the
 * Unicorn emulator). Emulator instruction counts, NOT pedal cycles: the pedal's
 * slot-load meter decides. Compiled with the firmware's flags and overlay placement. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#include "effects/common/frost_dsp.c"
#include "effects/extras/extras.c"
#include "effects/brownface/brownface.c"
static FrostHarmTrem bench_htrem;
static FrostBrownface bench_bf;
float bench_x[64],bench_y[64],bench_p[8];
uint32_t bench_rng=1u;unsigned bench_t;
void *memset(void *d,int c,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)c;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
void bench_reset(unsigned k)
{
    bench_t=0;bench_rng=1u;
    if(k==0)frost_harmtrem_reset(&bench_htrem);else frost_brownface_reset(&bench_bf);
}
/* kind 0: silence, 1: low chord, 2: the chord plus a pick-like noise burst every 0.4 s. */
void bench_fill(unsigned kind)
{
    unsigned i;
    for(i=0;i<64u;++i,++bench_t){
        float v=0.0f;
        if(kind){
            float t=(float)bench_t*(1.0f/44100.0f),a=82.41f*t,b=123.47f*t,c=164.81f*t;
            v=0.12f*(frost_sin01(a-(float)(int)a)+0.8f*frost_sin01(b-(float)(int)b)+0.6f*frost_sin01(c-(float)(int)c));
            if(kind==2 && bench_t%17640u<200u){bench_rng=bench_rng*1664525u+1013904223u;v+=0.2f*((float)(int32_t)bench_rng*(1.0f/2147483648.0f));}
        }
        bench_x[i]=v;
    }
}
void bench_block(unsigned k)
{
    unsigned i;
    if(k==0){for(i=0;i<64u;++i)bench_y[i]=frost_harmtrem_sample(&bench_htrem,bench_x[i],bench_p);}
    else frost_brownface_block(&bench_bf,bench_x,bench_y,64u,bench_p,0);
}
void _start(void){for(;;);}
