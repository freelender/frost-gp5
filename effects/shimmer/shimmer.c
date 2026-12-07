#include "shimmer.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_shimmer_reset(FrostShimmer *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}
/* The ring word d half-rate samples old, 0 until it has been written since the reset
 * (the ring is never bulk-cleared; valid counts the samples written). */
static inline __attribute__((always_inline)) float shimmer_tap(const FrostDelay *m,unsigned d)
{unsigned i;if(d>m->valid)return 0.0f;i=m->position>=d?m->position-d:m->position+FROST_DELAY_PCM-d;return frost_unpcm16(m->line.pcm[i]);}
/* Schroeder allpass on ring words [base, base+len): w = x + g w[-len], out = w[-len] - g w.
 * Unwritten words read as 0 (the allpasses advance with the ring, so valid covers them). */
static inline __attribute__((always_inline)) float shimmer_allpass(FrostDelay *m,unsigned base,unsigned len,unsigned *at,float x,float g)
{
    unsigned k=*at;float old=m->valid>=len?frost_unpcm16(m->line.pcm[base+k]):0.0f,w=x+g*old;
    m->line.pcm[base+k]=frost_pcm16(w);*at=k+1u==len?0u:k+1u;return old-g*w;
}
/* desired: TIME in half-rate samples (>= 1,323, so d >= 283); sh: octave share; a: low-pass pole at the half rate;
 * fb: feedback; g: allpass gain. Knob-derived, once per block. */
static inline __attribute__((always_inline)) float shimmer_echo_h(FrostShimmer *s,FrostDelay *m,float u,float desired,float sh,float a,float fb,float g)
{
    float diff,plain,up,wa,echo;unsigned d,ga,gb;
    if(!s->distance)s->distance=desired;
    diff=desired-s->distance;s->distance+=frost_clampf(diff*(1.0f/512.0f),-2.0f,2.0f);   /* glide, as TAPE */
    d=(unsigned)s->distance-FROST_SHIMMER_AP_DELAY;
    ga=s->grain;gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);s->grain=(ga+1u)&(FROST_SHIMMER_GRAIN-1u);
    /* triangle window of tap a; tap b's is 1 - wa (half a grain apart) */
    wa=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
    plain=shimmer_tap(m,d);
    {float ta=shimmer_tap(m,d+FROST_SHIMMER_GRAIN-ga),tb=shimmer_tap(m,d+FROST_SHIMMER_GRAIN-gb);up=tb+wa*(ta-tb);}
    echo=plain+sh*(up-plain);
    echo=shimmer_allpass(m,FROST_SHIMMER_AP1_BASE,FROST_SHIMMER_AP1,&s->ap1,echo,g);
    echo=shimmer_allpass(m,FROST_SHIMMER_AP2_BASE,FROST_SHIMMER_AP2,&s->ap2,echo,g);
    echo=frost_lp(&s->lp[1],frost_lp(&s->lp[0],echo,a),a);
    echo=frost_hp(&s->hp,echo,FROST_DR_POLE(frost_onepole(80.0f)));
    m->line.pcm[m->position]=frost_pcm16(u+fb*echo);
    if(++m->position==FROST_DELAY_PCM)m->position=0;if(m->valid<FROST_DELAY_PCM)++m->valid;
    return echo;
}
FROST_HOT FROST_NOINLINE FROST_OVL(shimmer) void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;
    const float desired=p[0]*22.05f,fb=0.95f*p[1]*0.01f,mix=p[2]*0.01f,sh=p[3]*0.01f,
        a=FROST_DR_POLE(frost_onepole(1500.0f+55.0f*p[4])),g=0.007f*p[5];
    (void)p_start;
    for(i=0;i<n;++i){
        float u=0.0f,echo=0.0f,xi=x[i];unsigned odd=frost_dr_in(&m->rate,xi,&u);
        if(odd)echo=shimmer_echo_h(s,m,u,desired,sh,a,fb,g);
        echo=frost_dr_out(m->rate.a,echo,odd);
        y[i]=xi+(echo-xi)*mix;
    }
}
FROST_NOINLINE FROST_OVL(shimmer) float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
