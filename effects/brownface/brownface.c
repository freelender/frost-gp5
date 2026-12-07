#include "brownface.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
void frost_brownface_reset(FrostBrownface *s){s->phase=0.0f;s->ic1=0.0f;s->ic2=0.0f;}
/* LFO 0..1 from the triangle t (-1..1): morph weights m1 (tri -> parabola) and
 * m2 (parabola -> soft square, drive 1 + 2.5*m2) are set once per block. */
static inline __attribute__((always_inline)) float brownface_lfo(float phase,float m1,float m2,float drive)
{
    float t=frost_triangle01(phase),par=t*(2.0f-frost_absf(t)),l=t+(par-t)*m1;
    if(m2>0.0f){
        float d=frost_clampf(par*drive,-1.0f,1.0f),sq=d*(1.5f-0.5f*d*d);
        l+=(sq-l)*m2;
    }
    return 0.5f+0.5f*l;
}
FROST_HOT FROST_NOINLINE FROST_OVL(brownface) void frost_brownface_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostBrownface *s=(FrostBrownface *)state;unsigned i;
    const float inc=p[0]*(1.0f/FROST_FS),depth=frost_clampf(p[1]*0.01f,0.0f,1.0f),shape=frost_clampf(p[3]*0.01f,0.0f,1.0f),
        m1=frost_clampf(2.0f*shape,0.0f,1.0f),m2=frost_clampf(2.0f*shape-1.0f,0.0f,1.0f),drive=1.0f+2.5f*m2,
        level=1.0f+0.22f*depth;
    float phase=s->phase;
    (void)p_start;
    if(p[4]>=0.5f){   /* STANDARD: amplitude tremolo */
        for(i=0;i<n;++i){
            float u=brownface_lfo(phase,m1,m2,drive);
            phase+=inc;if(phase>=1.0f)phase-=1.0f;
            y[i]=x[i]*(1.0f-depth*(1.0f-u))*level;
        }
    }else{            /* HARMONIC: TPT SVF crossover, bands in opposite phase */
        float c1=s->ic1,c2=s->ic2;
        const float k=1.41421356f,x0=FROST_PI*frost_clampf(p[2],250.0f,2000.0f)*(1.0f/FROST_FS),x2=x0*x0,
            g=x0*(1.0f+x2*(0.33333333f+x2*0.13333333f)),a1=1.0f/(1.0f+g*(g+k)),a2=g*a1,a3=g*a2;
        for(i=0;i<n;++i){
            float u=brownface_lfo(phase,m1,m2,drive),v3=x[i]-c2,v1=a1*c1+a2*v3,v2=c2+a2*c1+a3*v3,lp=v2,hp=x[i]-k*v1-v2;
            c1=2.0f*v1-c1;c2=2.0f*v2-c2;
            phase+=inc;if(phase>=1.0f)phase-=1.0f;
            y[i]=(lp*(1.0f-depth*(1.0f-u))-hp*(1.0f-depth*u))*level;
        }
        if(!(c1>-16.0f && c1<16.0f && c2>-16.0f && c2<16.0f)){c1=c2=0.0f;}   /* never keep a runaway state */
        s->ic1=c1;s->ic2=c2;
    }
    s->phase=phase>=0.0f && phase<1.0f?phase:0.0f;
}
FROST_HOT FROST_NOINLINE FROST_OVL(brownface) float frost_brownface_sample(FrostBrownface *s,float x,const float *p)
{float y;frost_brownface_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
