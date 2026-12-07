#include "shimmer.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_shimmer_reset(FrostShimmer *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}
/* Tank line lengths at SIZE 100 (half-rate samples, mutually prime, 136..185 ms). */
typedef char ShimClearCovers[((1024u*43u)>>2)==FROST_SHIMMER_WORDS/2u?1:-1];
#define SHIM_L0 3001u
#define SHIM_L1 3359u
#define SHIM_L2 3739u
#define SHIM_L3 4091u
/* The word d samples old in a power-of-two region (mask). The ring was cleared after the
 * reset (frost_shimmer_block), so no validity check. */
static inline __attribute__((always_inline)) float shim_read(const FrostDelay *m,unsigned base,unsigned mask,unsigned n,unsigned d)
{return frost_unpcm16(m->line.pcm[base+((n-d)&mask)]);}
/* Store: railed, truncated toward zero (a magnitude bias under 1 LSB, which also lets the
 * tail decay to exact zero); cheaper than frost_pcm16's rounding. */
static inline __attribute__((always_inline)) void shim_write(FrostDelay *m,unsigned base,unsigned mask,unsigned n,float v)
{v*=8192.0f;if(v>32767.0f)v=32767.0f;if(v< -32767.0f)v=-32767.0f;m->line.pcm[base+(n&mask)]=(int16_t)(int32_t)v;}
/* Schroeder allpass of length len in a power-of-two region. */
static inline __attribute__((always_inline)) float shim_allpass(FrostDelay *m,unsigned base,unsigned mask,unsigned n,unsigned len,float x,float g)
{float old=shim_read(m,base,mask,n,len),w=x+g*old;shim_write(m,base,mask,n,w);return old-g*w;}
/* Knob-derived, once per block. */
typedef struct { float sh,keep,a,hp; unsigned l0,l1,l2,l3; } ShimK;
/* One half-rate step. z: the four damping states, the octave high-pass and n, in locals of the block loop (kept
 * in registers instead of reloaded from the slot state every step). */
static inline __attribute__((always_inline)) float shimmer_h(FrostDelay *m,float *z,unsigned n,float u,const ShimK *k)
{
    const unsigned M=FROST_SHIMMER_LINE-1u;
    float o0,o1,o2,o3,a,b,c,d,up,x,y,w;unsigned ga,gb;
    /* tank outputs, damped */
    o0=frost_lp(&z[0],shim_read(m,0u*FROST_SHIMMER_LINE,M,n,k->l0),k->a);
    o1=frost_lp(&z[1],shim_read(m,1u*FROST_SHIMMER_LINE,M,n,k->l1),k->a);
    o2=frost_lp(&z[2],shim_read(m,2u*FROST_SHIMMER_LINE,M,n,k->l2),k->a);
    o3=frost_lp(&z[3],shim_read(m,3u*FROST_SHIMMER_LINE,M,n,k->l3),k->a);
    a=o0+o1;b=o0-o1;c=o2+o3;d=o2-o3;
    /* octave up of the tank's sum (a+c)/2: two grains reading the pitch buffer at double speed */
    /* (a+c)/2 holds the diffused input of every line at different delays, so it comes back
     * at about half level: the octave path runs at gain DECAY*SHIMMER*2 to make up for it. A
     * 150 Hz high-pass keeps the one frequency the octave cannot move (DC, where the lines do
     * add up) out of that loop. */
    x=0.5f*(a+c);shim_write(m,FROST_SHIMMER_PITCH,M,n,x-frost_lp(&z[4],x,k->hp));
    ga=n&(FROST_SHIMMER_GRAIN-1u);gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);
    /* triangular windows summing to 1 (loop gain <= DECAY whatever the signal); tap a's is x */
    x=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
    y=shim_read(m,FROST_SHIMMER_PITCH,M,n,FROST_SHIMMER_GRAIN-gb);
    up=k->sh*(y+x*(shim_read(m,FROST_SHIMMER_PITCH,M,n,FROST_SHIMMER_GRAIN-ga)-y));
    /* the octave joins the input ahead of the diffusers (u arrives at half level), so it is
     * smeared like the dry and enters every line: (a+c)/2 reads it back at gain DECAY*SHIMMER */
    w=shim_allpass(m,FROST_SHIMMER_AP1,511u,n,337u,u+up,0.62f);
    w=shim_allpass(m,FROST_SHIMMER_AP2,1023u,n,797u,w,0.62f);
    /* Hadamard feedback (orthonormal, scaled by DECAY*(1-SHIMMER)) */
    shim_write(m,0u*FROST_SHIMMER_LINE,M,n,w+k->keep*(a+c));
    shim_write(m,1u*FROST_SHIMMER_LINE,M,n,w+k->keep*(b+d));
    shim_write(m,2u*FROST_SHIMMER_LINE,M,n,w+k->keep*(a-c));
    shim_write(m,3u*FROST_SHIMMER_LINE,M,n,w+k->keep*(b-d));
    return 0.5f*(a+d);
}
FROST_HOT FROST_NOINLINE FROST_OVL(shimmer) void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;ShimK k;
    const float decay=p[0]*0.01f,sh=p[1]*0.01f,mix=p[2]*0.01f,size=0.3f+0.007f*p[4];
    float g=0.6f+0.37f*decay;
    k.keep=0.5f*g*(1.0f-sh*sh);k.sh=1.5f*g*sh;
    k.a=FROST_DR_POLE(frost_onepole(1800.0f+80.0f*p[3]));k.hp=FROST_DR_POLE(frost_onepole(150.0f));
    k.l0=(unsigned)(size*(float)SHIM_L0);k.l1=(unsigned)(size*(float)SHIM_L1);k.l2=(unsigned)(size*(float)SHIM_L2);k.l3=(unsigned)(size*(float)SHIM_L3);
    (void)p_start;
    /* After a reset the ring holds another effect's words: clear it in pieces over the
     * first 1,024 samples (16 blocks, 23 ms; 10.75 32-bit words per sample, so the block
     * and sample entries finish together), passing the dry signal meanwhile. No validity
     * checks afterwards and no long clear in one block. */
    if(s->clear<1024u){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>1024u)c=1024u;
        b=(s->clear*43u)>>2;e=(c*43u)>>2;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i)y[i]=x[i]-0.5f*mix*x[i];
        return;
    }
    {float z[5];unsigned t=s->n;z[0]=s->lp[0];z[1]=s->lp[1];z[2]=s->lp[2];z[3]=s->lp[3];z[4]=s->lp[4];
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&m->rate,xi,&u);
        if(odd){wet=shimmer_h(m,z,t,0.5f*u,&k);++t;}
        wet=frost_dr_out(m->rate.a,wet,odd);
        y[i]=xi+mix*(wet-0.5f*xi);
    }
    s->n=t;s->lp[0]=z[0];s->lp[1]=z[1];s->lp[2]=z[2];s->lp[3]=z[3];s->lp[4]=z[4];}
}
FROST_NOINLINE FROST_OVL(shimmer) float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
