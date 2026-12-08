#include "tape_sat.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_tapesat_reset(FrostTapeSat *s)
{
    s->pre=s->de=s->tone=s->flux=s->aa=s->bump1=s->bump2=s->dcx=s->dcy=0.0f;
}
/* One block: the knob-derived values are computed once. The per-sample entry
 * is a one-sample block, so both paths use the same arithmetic. */
FROST_HOT FROST_NOINLINE FROST_OVL(tapesat) void frost_tapesat_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostTapeSat *s=(FrostTapeSat *)state;unsigned i;
    const float pre_amt=0.7f,inv_pre=1.0f/(1.0f+0.7f),
        bias=frost_clampf(p[1]*0.01f,0.0f,1.0f),
        bias_off=(1.0f-bias)*0.4f,                             /* asymmetry: 0.4 at 0, none at 100 */
        hyst=0.30f+0.45f*bias,                                 /* 0..100 -> 0.30..0.75 */
        /* record gain 1..27.9, times (1-hyst) to cancel the flux loop's 1/(1-hyst) */
        drive=frost_exp2(p[0]*0.048f)*(1.0f-hyst),
        a_pre=frost_onepole(1500.0f),
        tone_hz=frost_clampf(2000.0f*frost_exp2(p[2]*0.033219f),1000.0f,20000.0f),
        a_tone=frost_onepole(tone_hz),
        mix=frost_clampf(p[3]*0.01f,0.0f,1.0f),
        level=frost_level(p[4]);
    /* Playback head bump: TPT state-variable band-pass at 85 Hz, Q = 1
     * (k = 1/Q). The band output is added to the direct path: +3 dB at the
     * bump and nothing at DC, so the low end stays tight. */
    const float hb_x=FROST_PI*85.0f*(1.0f/FROST_FS),hb_x2=hb_x*hb_x,
        hb_g=hb_x*(1.0f+hb_x2*(1.0f/3.0f)),
        hb_a1=1.0f/(1.0f+hb_g*(hb_g+1.0f)),hb_a2=hb_g*hb_a1,hb_a3=hb_g*hb_a2;
    float pre=s->pre,de=s->de,tone=s->tone,flux=s->flux,aa=s->aa,
        c1=s->bump1,c2=s->bump2,dcx=s->dcx,dcy=s->dcy;
    (void)p_start;
    for(i=0;i<n;++i){
        float xin=x[i],u,sat,wet,d;
        /* Record pre-emphasis: one-pole high shelf (flat at DC, +4.6 dB up top). */
        pre+=a_pre*(xin-pre);
        u=drive*(xin+pre_amt*(xin-pre))+bias_off;
        /* Magnetic saturation with flux feedback: the previous flux biases the
         * next sample, which opens a hysteresis loop. ADAA1 keeps the strong
         * drive from aliasing. */
        sat=frost_soft_clip_aa(&aa,u+hyst*flux);
        flux=sat;
        /* Playback de-emphasis: inverse of the record shelf. */
        de+=a_pre*(sat-de);
        wet=(sat+pre_amt*de)*inv_pre;
        /* Head bump. */
        {float v3=wet-c2,v1=hb_a1*c1+hb_a2*v3,v2=c2+hb_a2*c1+hb_a3*v3;
         c1=2.0f*v1-c1;c2=2.0f*v2-c2;wet+=0.45f*v1;}
        /* Gap loss / TONE low-pass. */
        tone+=a_tone*(wet-tone);wet=tone;
        /* DC blocker: BIAS offsets and the asymmetric loop must not reach the chain. */
        d=wet-dcx+0.997f*dcy;dcx=wet;dcy=d;wet=d;
        /* MIX and LEVEL; 0.42 normalizes the saturated path to the dry level. */
        y[i]=(xin+(0.42f*wet-xin)*mix)*level;
    }
    /* Never keep a runaway state (bounded signals keep all of these small). */
    if(!(c1>-8.0f && c1<8.0f && c2>-8.0f && c2<8.0f)){c1=c2=0.0f;}
    if(!(flux>-2.0f && flux<2.0f))flux=0.0f;
    s->pre=pre;s->de=de;s->tone=tone;s->flux=flux;s->aa=aa;
    s->bump1=c1;s->bump2=c2;s->dcx=dcx;s->dcy=dcy;
}
FROST_HOT FROST_NOINLINE FROST_OVL(tapesat) float frost_tapesat_sample(FrostTapeSat *s,float x,const float *p)
{float y;frost_tapesat_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
