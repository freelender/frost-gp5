#include "freeze.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define FZ_M (FROST_FREEZE_LEN-1u)
#define FZ_HALF (FROST_FREEZE_LEN/2u)
#define FZ_B_AP1 (2u*FROST_FREEZE_LEN)
#define FZ_B_AP2 (FZ_B_AP1+FROST_FREEZE_AP1)
#define FZ_G 0.65f                      /* allpass coefficient: more diffusion hides the loop period */
#define FZ_QUIET 1.0e-5f                /* an envelope under this is silent (-100 dB) */
#define FZ_CLEAR 1024u                  /* samples to clear the workspace in after a reset */
#define FZ_CLEAR_STEP 9u                /* 32-bit words a sample: 9 x 1,024 covers FROST_FREEZE_WORDS / 2 */
typedef char FzClearCovers[(FZ_CLEAR*FZ_CLEAR_STEP*2u>=FROST_FREEZE_WORDS)?1:-1];

/* HOLD starts as "on", so a preset loaded with HOLD already ON does not freeze silence. */
void frost_freeze_reset(FrostFreeze *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->hold=1u;if(r){r->position=r->valid=0;}}

/* Store: truncated toward zero and saturated (as SHIMMER: +/- 4.0 full scale). */
static inline __attribute__((always_inline)) void fz_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at]=(int16_t)q;}
/* Short allpass on its own small ring (position *a, length len). */
static inline __attribute__((always_inline)) float fz_ap(int16_t *b,unsigned base,unsigned *a,unsigned len,float x)
{unsigned i=*a;float d=frost_unpcm16(b[base+i]),w=x+FZ_G*d;fz_wr(b,base+i,w);*a=i+1u==len?0u:i+1u;return d-FZ_G*w;}
/* The frozen ring read by two heads half a ring apart: head 1 forwards, head 2 backwards, so
 * the decay (or attack) of the note inside the ring runs both ways and no slope repeats. Each
 * head's window is zero where it crosses the seam (index seam: oldest; seam-1: newest): head 1
 * at r=0, head 2 at r=FZ_HALF. The two heads are nearly uncorrelated, so the windows are
 * equal power (parabolic approximation, wa^2+wb^2 within 1% of 1) instead of summing to 1,
 * which dipped 3 dB in the middle and pulsed at the loop rate. */
static inline __attribute__((always_inline)) float fz_heads(const int16_t *ring,unsigned seam,unsigned r)
{
    float w=(float)(r<FZ_HALF?r:FROST_FREEZE_LEN-r)*(1.0f/(float)FZ_HALF);
    float wa=w*(1.8284f-0.8284f*w),wb=(1.0f-w)*(1.0f+0.8284f*w);
    unsigned i1=(seam+r)&FZ_M,i2=(seam+FROST_FREEZE_LEN-1u-((r+FZ_HALF)&FZ_M))&FZ_M;
    return wa*frost_unpcm16(ring[i1])+wb*frost_unpcm16(ring[i2]);
}

FROST_HOT FROST_NOINLINE FROST_OVL(freeze) void frost_freeze_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostFreeze *s=(FrostFreeze *)state;int16_t *b=s->ring->line.pcm;unsigned i;
    const unsigned hold=p[0]>=0.5f;
    /* RISE 10 ms .. 2 s and FALL 20 ms .. 4 s (both a factor 200, exponential over the knob);
     * one-pole follower coefficient 1 / (1 + tau * fs) */
    const float rise_s=0.010f*frost_exp2(p[1]*0.076439f),fall_s=0.020f*frost_exp2(p[2]*0.076439f),
        a_rise=1.0f/(1.0f+rise_s*FROST_FS),a_fall=1.0f/(1.0f+fall_s*FROST_FS),
        a_tone=frost_onepole(800.0f*frost_exp2(p[3]*0.043219f)),   /* 800 Hz .. 16 kHz */
        level=frost_clampf(p[4]*0.01f,0.0f,1.0f);
    unsigned rec=s->rec,play=s->play,seam=s->seam,r=s->r,oseam=s->oseam,orr=s->orr,a1=s->a1,a2=s->a2,last=s->hold;
    float env=s->env,oenv=s->oenv,tone=s->tone;
    (void)p_start;
    /* After a reset the workspace holds another effect's words: clear it in pieces, dry only. */
    if(s->clear<FZ_CLEAR){
        uint32_t *w=(uint32_t *)(void *)b;unsigned c=s->clear+n,from,to;
        if(c>FZ_CLEAR)c=FZ_CLEAR;
        from=s->clear*FZ_CLEAR_STEP;to=c*FZ_CLEAR_STEP;if(to>FROST_FREEZE_WORDS/2u)to=FROST_FREEZE_WORDS/2u;
        for(i=from;i<to;++i)w[i]=0u;
        s->clear=c;s->hold=hold;
        for(i=0;i<n;++i)y[i]=x[i];
        return;
    }
    for(i=0;i<n;++i){
        float xi=x[i],v;
        if(hold && !last){
            /* HOLD ON: freeze the ring being recorded; a drone still sounding fades out as the old one */
            if(env>FZ_QUIET){oseam=seam;orr=r;oenv=env;}
            play^=1u;seam=rec;r=0u;env=0.0f;
        }
        last=hold;
        /* record into the other ring, unless the old drone still plays from it */
        if(oenv<=FZ_QUIET){fz_wr(b,((play^1u)*FROST_FREEZE_LEN)+rec,xi);oenv=0.0f;}
        rec=(rec+1u)&FZ_M;
        env+=a_rise*(1.0f-env)*(float)hold-a_fall*env*(float)(hold^1u);
        if(!hold && env<FZ_QUIET)env=0.0f;
        if(env==0.0f && oenv==0.0f){y[i]=xi;continue;}   /* no drone: the dry signal only */
        v=0.0f;
        if(env>0.0f){v=env*fz_heads(b+play*FROST_FREEZE_LEN,seam,r);r=(r+1u)&FZ_M;}
        if(oenv>0.0f){v+=oenv*fz_heads(b+(play^1u)*FROST_FREEZE_LEN,oseam,orr);orr=(orr+1u)&FZ_M;oenv-=a_fall*oenv;}
        /* diffusion, then TONE */
        v=fz_ap(b,FZ_B_AP1,&a1,FROST_FREEZE_AP1,v);
        v=fz_ap(b,FZ_B_AP2,&a2,FROST_FREEZE_AP2,v);
        tone+=a_tone*(v-tone);
        y[i]=xi+level*tone;
    }
    if(!(tone>-8.0f && tone<8.0f))tone=0.0f;
    s->rec=rec;s->play=play;s->seam=seam;s->r=r;s->oseam=oseam;s->orr=orr;s->a1=a1;s->a2=a2;s->hold=last;
    s->env=env;s->oenv=oenv;s->tone=tone;
}
FROST_HOT FROST_NOINLINE FROST_OVL(freeze) float frost_freeze_sample(FrostFreeze *s,float x,const float *p)
{float y;frost_freeze_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
