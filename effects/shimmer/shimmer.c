#include "shimmer.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_shimmer_reset(FrostShimmer *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->dir=1.0f;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Line lengths in quarter-rate samples (11,025 Hz): Dattorro's figures (29,761 Hz) scaled
 * a little short so the plate stays tight. */
#define SH_I1 45u
#define SH_I2 34u
#define SH_I3 121u
#define SH_I4 89u
#define SH_MA 214u                 /* modulated tank allpasses, +/- SH_EXC samples */
#define SH_MB 289u
#define SH_EXC 5u
#define SH_DA1 1400u
#define SH_AA 574u
#define SH_DA2 1185u
#define SH_DB1 1325u
#define SH_AB 846u
#define SH_DB2 1008u
/* region bases: each line reserves its longest read plus two words */
#define B_I1 0u
#define B_I2 (B_I1+SH_I1+2u)
#define B_I3 (B_I2+SH_I2+2u)
#define B_I4 (B_I3+SH_I3+2u)
#define B_MA (B_I4+SH_I4+2u)
#define B_DA1 (B_MA+SH_MA+SH_EXC+2u)
#define B_AA (B_DA1+SH_DA1+2u)
#define B_DA2 (B_AA+SH_AA+2u)
#define B_MB (B_DA2+SH_DA2+2u)
#define B_DB1 (B_MB+SH_MB+SH_EXC+2u)
#define B_AB (B_DB1+SH_DB1+2u)
#define B_DB2 (B_AB+SH_AB+2u)
#define B_P (B_DB2+SH_DB2+2u)
typedef char ShimLinesFit[(B_P+FROST_SHIMMER_GRAIN+2u<=FROST_SHIMMER_WORDS)?1:-1];
typedef char ShimClearCovers[(1024u*8u)==FROST_SHIMMER_WORDS/2u?1:-1];
#define SH_M (FROST_SHIMMER_WORDS-1u)
#define SH_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole over four samples */
#define SH_LFO_STEP (4.0f*0.6f/11025.0f)   /* triangle, 0.6 Hz */

/* One region, one pointer: a word written at step t sits at (base-t); d steps later it is
 * read at (base+d-t). The region was cleared after the reset, so no validity check. */
static inline __attribute__((always_inline)) float sh_rd(const int16_t *b,unsigned base,unsigned t,unsigned d)
{return frost_unpcm16(b[(base+d-t)&SH_M]);}
/* Store: truncated toward zero (lets the tail decay to exact zero), then saturated in the
 * integer unit (one SSAT on the pedal); cheaper than frost_pcm16's rounding. */
static inline __attribute__((always_inline)) void sh_wr(int16_t *b,unsigned base,unsigned t,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[(base-t)&SH_M]=(int16_t)q;}
static inline __attribute__((always_inline)) float sh_ap(int16_t *b,unsigned base,unsigned t,unsigned len,float x,float g)
{float d=sh_rd(b,base,t,len),w=x+g*d;sh_wr(b,base,t,w);return d-g*w;}
/* Allpass read at a fractional length (linear interpolation): the tank's slow movement. */
static inline __attribute__((always_inline)) float sh_ap_mod(int16_t *b,unsigned base,unsigned t,float len,float x,float g)
{unsigned i=(unsigned)len;float f=len-(float)i,d0=sh_rd(b,base,t,i),d=d0+f*(sh_rd(b,base,t,i+1u)-d0),w=x+g*d;sh_wr(b,base,t,w);return d-g*w;}

/* Knob-derived, once per block. */
typedef struct { float dec,sh,damp,bw,lo,hi; unsigned la1,la2,lb1,lb2,ta1,ta2,tb1,tb2; } ShimK;
/* One quarter-rate step. z: input band limit, the octave's band-pass (2), the two damping
 * low-passes; lfo/dir the triangle; all in locals of the block loop. */
static inline __attribute__((always_inline)) float shimmer_h(int16_t *b,float *z,float *lfo,float *dir,unsigned t,float u,const ShimK *k)
{
    float l,x,pa,pb,up,in,fa,fb,va,vb,out;unsigned ga,gb;
    /* triangle LFO, +/-1 */
    l=*lfo+*dir*SH_LFO_STEP;if(l>1.0f){l=2.0f-l;*dir=-*dir;}else if(l< -1.0f){l=-2.0f-l;*dir=-*dir;}*lfo=l;
    /* the octave: two grains reading the pitch buffer at double speed, triangular windows
     * summing to 1, then 150 Hz..4 kHz so the grain edges and the climbing top stay soft */
    ga=t&(FROST_SHIMMER_GRAIN-1u);gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);
    x=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
    pb=sh_rd(b,B_P,t,FROST_SHIMMER_GRAIN-gb);pa=sh_rd(b,B_P,t,FROST_SHIMMER_GRAIN-ga);
    up=frost_lp(&z[1],pb+x*(pa-pb),k->hi);up-=frost_lp(&z[2],up,k->lo);
    /* input: band-limited dry plus the octave, through four diffusers */
    in=frost_lp(&z[0],u,k->bw)+k->sh*up;
    in=sh_ap(b,B_I1,t,SH_I1,in,0.75f);
    in=sh_ap(b,B_I2,t,SH_I2,in,0.75f);
    in=sh_ap(b,B_I3,t,SH_I3,in,0.625f);
    in=sh_ap(b,B_I4,t,SH_I4,in,0.625f);
    /* tank: each branch is fed by the other's last delay */
    fa=in+k->dec*sh_rd(b,B_DB2,t,k->lb2);
    fb=in+k->dec*sh_rd(b,B_DA2,t,k->la2);
    va=sh_ap_mod(b,B_MA,t,(float)SH_MA+(float)SH_EXC*l,fa,0.7f);
    vb=sh_ap_mod(b,B_MB,t,(float)SH_MB-(float)SH_EXC*l,fb,0.7f);
    sh_wr(b,B_DA1,t,va);sh_wr(b,B_DB1,t,vb);
    va=k->dec*frost_lp(&z[3],sh_rd(b,B_DA1,t,k->la1),k->damp);
    vb=k->dec*frost_lp(&z[4],sh_rd(b,B_DB1,t,k->lb1),k->damp);
    sh_wr(b,B_DA2,t,sh_ap(b,B_AA,t,SH_AA,va,0.5f));
    sh_wr(b,B_DB2,t,sh_ap(b,B_AB,t,SH_AB,vb,0.5f));
    /* mono output: taps spread over both branches */
    out=0.6f*(sh_rd(b,B_DA1,t,k->ta1)+sh_rd(b,B_DB1,t,k->tb1)-sh_rd(b,B_DA2,t,k->ta2)-sh_rd(b,B_DB2,t,k->tb2));
    sh_wr(b,B_P,t,out);
    return out;
}
FROST_HOT FROST_NOINLINE FROST_OVL(shimmer) void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;ShimK k;
    const float mix=p[2]*0.01f,size=0.4f+0.006f*p[4];
    (void)p_start;
    k.dec=0.45f+0.0049f*p[0];
    k.sh=0.55f*p[1]*0.01f;
    k.damp=SH_QPOLE(frost_onepole(1200.0f+40.0f*p[3]));
    k.bw=SH_QPOLE(frost_onepole(4500.0f));
    k.hi=SH_QPOLE(frost_onepole(4000.0f));
    k.lo=SH_QPOLE(frost_onepole(150.0f));
    k.la1=(unsigned)(size*(float)SH_DA1);k.la2=(unsigned)(size*(float)SH_DA2);
    k.lb1=(unsigned)(size*(float)SH_DB1);k.lb2=(unsigned)(size*(float)SH_DB2);
    k.ta1=k.la1/3u+1u;k.tb1=k.lb1/2u+1u;k.ta2=k.la2/2u+1u;k.tb2=k.lb2/3u+1u;
    /* After a reset the ring holds another effect's words: clear the region in pieces over
     * the first 1,024 samples (16 blocks, 23 ms; 8 32-bit words per sample, so the block
     * and sample entries finish together), passing the dry signal meanwhile. */
    if(s->clear<1024u){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>1024u)c=1024u;
        b=s->clear*8u;e=c*8u;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i)y[i]=x[i]-0.5f*mix*x[i];
        return;
    }
    /* The tank runs at a quarter of the sample rate: every second half-rate sample feeds it
     * the pair's mean (the input is band-limited to 4.5 kHz) and the half-rate output
     * interpolates linearly between its results. */
    {float z[5],lfo=s->lfo,dir=s->dir,uh=s->uh,ol=s->ol;unsigned t=s->n,ph=s->ph;int16_t *b=m->line.pcm;
    z[0]=s->lp[0];z[1]=s->lp[1];z[2]=s->lp[2];z[3]=s->lp[3];z[4]=s->lp[4];
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&m->rate,xi,&u);
        if(odd){
            if(ph){float o=shimmer_h(b,z,&lfo,&dir,t,0.5f*(uh+u),&k);++t;wet=0.5f*(ol+o);ol=o;}
            else{wet=ol;uh=u;}
            ph^=1u;
        }
        wet=frost_dr_out(m->rate.a,wet,odd);
        y[i]=xi+mix*(wet-0.5f*xi);
    }
    s->n=t;s->ph=ph;s->uh=uh;s->ol=ol;s->lfo=lfo;s->dir=dir;s->lp[0]=z[0];s->lp[1]=z[1];s->lp[2]=z[2];s->lp[3]=z[3];s->lp[4]=z[4];}
}
FROST_NOINLINE FROST_OVL(shimmer) float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
