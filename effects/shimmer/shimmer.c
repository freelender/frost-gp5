#include "shimmer.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

/* The two LFOs start a quarter cycle apart (one rising from 0, one falling from the top). */
void frost_shimmer_reset(FrostShimmer *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->dir=1.0f;s->lfo2=1.0f;s->dir2=-1.0f;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Tank line lengths in quarter-rate samples (11,025 Hz): Dattorro's tank figures (29,761 Hz)
 * scaled a little short so the plate stays tight, each moved to a nearby prime; the two
 * input diffusers are long (22 and 39 ms), so the attack swells instead of slapping. */
#define SH_I1 241u                 /* input diffusers */
#define SH_I2 431u
#define SH_MA 211u                 /* first tank allpasses, +/- SH_EXC samples */
#define SH_MB 283u
#define SH_EXC 20u                 /* 1.8 ms: about 9 cents of slow detune in the loop */
#define SH_DA1 1567u
#define SH_AA 577u                 /* second tank allpasses (swept in HQ) */
#define SH_DA2 1321u
#define SH_DB1 1471u
#define SH_AB 853u
#define SH_DB2 1123u
/* Two rings of 8,192 words with their own pointers: the tank (quarter rate, t) in the first,
 * the pitch buffer (half rate, t2) in the second. Each tank line reserves its longest read
 * plus two words. */
#define B_I1 0u
#define B_I2 (B_I1+SH_I1+2u)
#define B_MA (B_I2+SH_I2+2u)
#define B_DA1 (B_MA+SH_MA+SH_EXC+2u)
#define B_AA (B_DA1+SH_DA1+2u)
#define B_DA2 (B_AA+SH_AA+SH_EXC+2u)
#define B_MB (B_DA2+SH_DA2+2u)
#define B_DB1 (B_MB+SH_MB+SH_EXC+2u)
#define B_AB (B_DB1+SH_DB1+2u)
#define B_DB2 (B_AB+SH_AB+SH_EXC+2u)
#define B_END (B_DB2+SH_DB2+2u)
/* The octave's diffusers (half-rate samples, primes): two on the octave itself (the second
 * swept by the 0.51 Hz LFO, +/- SH_DEXC), two more on its STEREO side. */
#define SH_D1 293u
#define SH_D2 467u
#define SH_DEXC 40u                /* 1.8 ms: the octave gently chorused (about 6 cents) */
#define SH_S1 331u
#define SH_S2 409u
#define H_P 0u
#define H_D1 (H_P+FROST_SHIMMER_GRAIN+2u)
#define H_D2 (H_D1+SH_D1+2u)
#define H_S1 (H_D2+SH_D2+SH_DEXC+2u)
#define H_S2 (H_S1+SH_S1+2u)
#define H_END (H_S2+SH_S2+2u)
#define SH_RING (FROST_SHIMMER_WORDS/2u)
typedef char ShimTankFits[(B_END<=SH_RING)?1:-1];
typedef char ShimPitchFits[(H_END<=SH_RING)?1:-1];
/* QUALITY HQ: a third region after the two rings (FROST_DELAY_WORDS has room), three small
 * rings with their own masks: X (tank rate, t) for one more swept allpass in each tank branch,
 * Y (half rate, t2) for two allpasses on the wet output, Z (half rate) for two on the STEREO
 * side. Lengths are primes. */
#define SH_XA 379u
#define SH_XB 449u
#define SH_Y1 557u
#define SH_Y2 743u
#define SH_Z1 401u
#define SH_Z2 509u
#define X_OFF FROST_SHIMMER_WORDS
#define X_M 2047u
#define X_A 0u
#define X_B (X_A+SH_XA+SH_EXC+2u)
#define Y_OFF (X_OFF+X_M+1u)
#define Y_M 2047u
#define Y_1 0u
#define Y_2 (Y_1+SH_Y1+2u)
#define Z_OFF (Y_OFF+Y_M+1u)
#define Z_M 1023u
#define Z_1 0u
#define Z_2 (Z_1+SH_Z1+2u)
#define SH_WORDS_HQ (Z_OFF+Z_M+1u)            /* int16 words cleared after a reset */
typedef char ShimXFits[(X_B+SH_XB+SH_EXC+2u<=X_M+1u)?1:-1];
typedef char ShimYFits[(Y_2+SH_Y2+SH_DEXC+2u<=Y_M+1u)?1:-1];
typedef char ShimZFits[(Z_2+SH_Z2+2u<=Z_M+1u)?1:-1];
typedef char ShimHqFits[(SH_WORDS_HQ<=FROST_DELAY_WORDS)?1:-1];
typedef char ShimClearCovers[(1024u*11u*2u)>=SH_WORDS_HQ?1:-1];
#define SH_M (SH_RING-1u)
/* Voicing (Valhalla-like balance on the same dry take): the plain reverb is the body, the
 * octave climbs inside it. SHIMMER 100: tank output down to 75 %, octave feed 0.55, tank
 * gives 3 % back, a direct octave halo of 0.8. Filters: input anti-alias 4 kHz (half
 * rate), octave pre-filter 4.5 kHz, octave back into the tank under 3.2 kHz, octave heard
 * under 3..9 kHz (TONE). */
#define SH_TKO 0.25f
#define SH_AIR 0.8f
#define SH_FB 0.55f
#define SH_DCOMP 0.03f
#define SH_AIN 4000.0f
#define SH_PRE 4500.0f
#define SH_HIT 3200.0f
#define SH_HIA0 3000.0f
#define SH_HIA1 60.0f
#define SH_HPOLE(a) FROST_DR_POLE(a)                  /* a full-rate pole over two samples */
#define SH_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole over four samples */
#define SH_LFO1_STEP (4.0f*0.73f/11025.0f)  /* triangles, 0.73 and 0.51 Hz */
#define SH_LFO2_STEP (4.0f*0.51f/11025.0f)

/* One ring, one pointer: a word written at step t sits at (base-t); d steps later it is
 * read at (base+d-t). The rings were cleared after the reset, so no validity check. */
static inline __attribute__((always_inline)) float sh_rdm(const int16_t *b,unsigned base,unsigned t,unsigned d,unsigned msk)
{return frost_unpcm16(b[(base+d-t)&msk]);}
#define sh_rd(b,base,t,d) sh_rdm(b,base,t,d,SH_M)
/* Store: truncated toward zero (lets the tail decay to exact zero), then saturated in the
 * integer unit (one SSAT on the pedal); cheaper than frost_pcm16's rounding. */
static inline __attribute__((always_inline)) void sh_wrm(int16_t *b,unsigned base,unsigned t,float v,unsigned msk)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[(base-t)&msk]=(int16_t)q;}
#define sh_wr(b,base,t,v) sh_wrm(b,base,t,v,SH_M)
static inline __attribute__((always_inline)) float sh_apm(int16_t *b,unsigned base,unsigned t,unsigned len,float x,float g,unsigned msk)
{float d=sh_rdm(b,base,t,len,msk),w=x+g*d;sh_wrm(b,base,t,w,msk);return d-g*w;}
#define sh_ap(b,base,t,len,x,g) sh_apm(b,base,t,len,x,g,SH_M)
/* Allpass read at a fractional length (linear interpolation): the tank's slow movement. */
static inline __attribute__((always_inline)) float sh_ap_modm(int16_t *b,unsigned base,unsigned t,float len,float x,float g,unsigned msk)
{unsigned i=(unsigned)len;float f=len-(float)i,d0=sh_rdm(b,base,t,i,msk),d=d0+f*(sh_rdm(b,base,t,i+1u,msk)-d0),w=x+g*d;sh_wrm(b,base,t,w,msk);return d-g*w;}
#define sh_ap_mod(b,base,t,len,x,g) sh_ap_modm(b,base,t,len,x,g,SH_M)
/* HQ only, out of line (in the shimmer overlay, so STD keeps its registers and its size):
 * a swept allpass on any ring. */
static FROST_NOINLINE FROST_OVL(shimmer) float sh_hq_ap(int16_t *b,unsigned base,unsigned t,float len,float x,float g,unsigned msk)
{return sh_ap_modm(b,base,t,len,x,g,msk);}
/* HQ tank: one more swept allpass in each branch (ring X), then the second allpasses swept too
 * (the opposite LFO, so the two in a branch move against each other). */
static FROST_NOINLINE FROST_OVL(shimmer) void sh_hq_tank(int16_t *b,unsigned t,float *va,float *vb,float l1,float l2)
{
    float a=sh_hq_ap(b+X_OFF,X_A,t,(float)SH_XA+(float)SH_EXC*l2,*va,0.5f,X_M);
    float c=sh_hq_ap(b+X_OFF,X_B,t,(float)SH_XB+(float)SH_EXC*l1,*vb,0.5f,X_M);
    *va=sh_hq_ap(b,B_AA,t,(float)SH_AA-(float)SH_EXC*l2,a,0.5f,SH_M);
    *vb=sh_hq_ap(b,B_AB,t,(float)SH_AB-(float)SH_EXC*l1,c,0.5f,SH_M);
}
/* HQ output: the whole wet through two more allpasses (ring Y, the second swept), and its
 * STEREO side through two others (ring Z). */
static FROST_NOINLINE FROST_OVL(shimmer) void sh_hq_out(int16_t *b,unsigned t2,float *wet,float *sv,unsigned st,float l)
{
    float w=sh_hq_ap(b+Y_OFF,Y_1,t2,(float)SH_Y1,*wet,0.5f,Y_M);
    *wet=sh_hq_ap(b+Y_OFF,Y_2,t2,(float)SH_Y2+(float)SH_DEXC*l,w,0.5f,Y_M);
    if(st){float v=sh_hq_ap(b+Z_OFF,Z_1,t2,(float)SH_Z1,*sv,0.5f,Z_M);*sv=sh_hq_ap(b+Z_OFF,Z_2,t2,(float)SH_Z2,v,0.5f,Z_M);}
}
/* HQ octave: four grains a quarter apart, parabolic windows 4q(1-q) (their power sums to a
 * constant within 0.03 dB; x 0.685 brings it to one), so every moment is a blend of three or
 * four grains and no seam stands out. *pa: grains 0 and 2, *pb: 1 and 3. */
static FROST_NOINLINE FROST_OVL(shimmer) void sh_hq_grains(const int16_t *h,unsigned t2,float *pa,float *pb)
{
    unsigned g[4],j;float w[4];
    g[0]=t2&(FROST_SHIMMER_GRAIN-1u);
    for(j=1;j<4u;++j)g[j]=(g[0]+j*(FROST_SHIMMER_GRAIN/4u))&(FROST_SHIMMER_GRAIN-1u);
    for(j=0;j<4u;++j){float q=(float)g[j]*(1.0f/(float)FROST_SHIMMER_GRAIN);w[j]=2.74f*q*(1.0f-q)*sh_rd(h,H_P,t2,FROST_SHIMMER_GRAIN-g[j]);}
    *pa=w[0]+w[2];*pb=w[1]+w[3];
}
/* Triangle LFO, +/-1. */
static inline __attribute__((always_inline)) float sh_tri(float *lfo,float *dir,float step)
{float l=*lfo+*dir*step;if(l>1.0f){l=2.0f-l;*dir=-*dir;}else if(l< -1.0f){l=-2.0f-l;*dir=-*dir;}*lfo=l;return l;}

/* Knob-derived, once per block. */
typedef struct { float dec,sh,air,tko,damp,ain,lo,hit,hia,pre; unsigned la1,la2,lb1,lb2,ta1,ta2,tb1,tb2; } ShimK;
/* One quarter-rate tank step. u: the dry input, up: the octave for the tank (already scaled).
 * z: input band limit, the two damping low-passes. *pn: the branch ends, for the pitch buffer. */
static inline __attribute__((always_inline)) float shimmer_tank(int16_t *b,unsigned hq,float *z,float *lfo,unsigned t,float u,float up,const ShimK *k,float *pn,float *ps)
{
    float l1,l2,in,da2,db2,fa,fb,va,vb,a1,b1,a2,b2;
    l1=sh_tri(&lfo[0],&lfo[1],SH_LFO1_STEP);l2=sh_tri(&lfo[2],&lfo[3],SH_LFO2_STEP);
    /* input: band-limited dry through two diffusers */
    in=sh_ap(b,B_I1,t,SH_I1,u,0.7f);
    in=sh_ap(b,B_I2,t,SH_I2,in,0.625f);
    /* each branch is fed by the other's last delay, plus the octave */
    da2=sh_rd(b,B_DA2,t,k->la2);db2=sh_rd(b,B_DB2,t,k->lb2);*pn=da2+db2;
    fa=in+up+k->dec*db2;
    fb=in+up+k->dec*da2;
    va=sh_ap_mod(b,B_MA,t,(float)SH_MA+(float)SH_EXC*l1,fa,-0.65f);
    vb=sh_ap_mod(b,B_MB,t,(float)SH_MB+(float)SH_EXC*l2,fb,-0.65f);
    sh_wr(b,B_DA1,t,va);sh_wr(b,B_DB1,t,vb);
    va=k->dec*frost_lp(&z[1],sh_rd(b,B_DA1,t,k->la1),k->damp);
    vb=k->dec*frost_lp(&z[2],sh_rd(b,B_DB1,t,k->lb1),k->damp);
    if(hq)sh_hq_tank(b,t,&va,&vb,l1,l2);   /* HQ: more, swept allpasses in each branch */
    else{va=sh_ap(b,B_AA,t,SH_AA,va,0.5f);vb=sh_ap(b,B_AB,t,SH_AB,vb,0.5f);}
    sh_wr(b,B_DA2,t,va);
    sh_wr(b,B_DB2,t,vb);
    /* output: late taps over both branches (the pad blooms rather than slaps). Mid: all
     * four; side: branch A minus branch B, so left = A, right = B and left + right is the
     * mono mix exactly. tko: how much of the plain (untransposed) tank is heard. */
    a1=sh_rd(b,B_DA1,t,k->ta1);b1=sh_rd(b,B_DB1,t,k->tb1);a2=sh_rd(b,B_DA2,t,k->ta2);b2=sh_rd(b,B_DB2,t,k->tb2);
    a1-=a2;b1-=b2;*ps=k->tko*(a1-b1);
    return k->tko*(a1+b1);
}
/* One half-rate octave step. pin: the tank's branch ends (interpolated to half rate).
 * Writes the pitch buffer, reads it an octave up, returns the air for the output and adds
 * the tank's share to *os. z: pre-filter, low cut, tank and air low-passes. */
static inline __attribute__((always_inline)) float shimmer_oct(int16_t *h,unsigned hq,float *z,unsigned t2,float pin,const ShimK *k,float *os,unsigned st,float *sa,float l)
{
    float x,wa,wb,g,pa,pb;unsigned ga,gb;
    /* the octave: two grains reading the pitch buffer at double speed, equal-power windows
     * (parabolic, wa^2+wb^2 ~ 1: the grains are mostly uncorrelated). The buffer's input
     * comes from the 11 kHz tank (nothing much above 5.5 kHz); one pole at 4.5 kHz softens
     * the interpolation's images so the octave stays under the 11 kHz Nyquist. */
    sh_wr(h,H_P,t2,frost_lp(&z[0],pin,k->pre));
    ga=t2&(FROST_SHIMMER_GRAIN-1u);gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);
    if(hq)sh_hq_grains(h,t2,&pa,&pb);
    else{
        x=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
        wa=x*(1.8284f-0.8284f*x);wb=(1.0f-x)*(1.0f+0.8284f*x);
        pa=wa*sh_rd(h,H_P,t2,FROST_SHIMMER_GRAIN-ga);pb=wb*sh_rd(h,H_P,t2,FROST_SHIMMER_GRAIN-gb);
    }
    g=pa+pb;
    g-=frost_lp(&z[1],g,k->lo);
    /* diffusion: the grains' seams and the octave's sparse partials smeared over ~35 ms,
     * the second allpass slowly swept, before the octave is heard or fed back */
    g=sh_ap(h,H_D1,t2,SH_D1,g,0.6f);
    g=sh_ap_mod(h,H_D2,t2,(float)SH_D2+(float)SH_DEXC*l,g,0.55f);
    /* STEREO: the two grains are uncorrelated, so their difference (low-cut, diffused by
     * two other allpasses and low-passed like the octave) spreads the octave left and
     * right; left + right is still the mono octave */
    if(st){float d=k->air*(pa-pb);d-=frost_lp(&z[4],d,k->lo);d=sh_ap(h,H_S1,t2,SH_S1,d,0.6f);
           *sa=frost_lp(&z[5],sh_ap(h,H_S2,t2,SH_S2,d,0.55f),k->hia);}
    /* to the output: up to TONE; to the tank: that, again under 3.5 kHz (two poles before
     * it drops to 11 kHz) */
    g=frost_lp(&z[3],g,k->hia);
    *os+=frost_lp(&z[2],g,k->hit);
    return k->air*g;
}
FROST_HOT FROST_NOINLINE FROST_OVL(shimmer) void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;ShimK k;
    const float mix=p[2]*0.01f,size=0.55f+0.0045f*p[4],shr=p[1]*0.01f;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned hq=p[6]>0.5f;         /* QUALITY: 0 STD, 1 HQ */
    (void)p_start;
    /* DECAY: tank gain 0.45 at 0, 0.92 at 78, 0.96 at 100 (a curve, so most of the knob
     * is in the long, pad-like range). SHIMMER, the whole knob: the plain reverb stays the
     * body (down to SH_TKO at most), the octave climbs from inside the loop (SH_FB, and the
     * tank gives SH_DCOMP back so it stays under unity) and only a halo of it (SH_AIR) is
     * heard directly. */
    k.dec=(0.45f+p[0]*(0.009045f-0.00003945f*p[0]))*(1.0f-SH_DCOMP*shr);
    k.sh=0.5f*SH_FB*shr;            /* the sum of two half-rate octave steps per tank step */
    k.air=SH_AIR*shr;
    k.tko=0.6f*(1.0f-SH_TKO*shr);   /* with the taps' 0.6 */
    /* HQ: its swept allpasses (linear interpolation) soften the top a little on every
     * pass, so the damping and the octave's low-pass open up to match STD's brightness */
    k.damp=SH_QPOLE(frost_onepole((1200.0f+40.0f*p[3])*(hq?2.2f:1.0f)));
    k.ain=SH_HPOLE(frost_onepole(SH_AIN));
    k.pre=SH_HPOLE(frost_onepole(SH_PRE));
    k.lo=SH_HPOLE(frost_onepole(300.0f));
    k.hit=SH_HPOLE(frost_onepole(SH_HIT));
    k.hia=SH_HPOLE(frost_onepole((SH_HIA0+SH_HIA1*p[3])*(hq?1.4f:1.0f)));
    k.la1=(unsigned)(size*(float)SH_DA1);k.la2=(unsigned)(size*(float)SH_DA2);
    k.lb1=(unsigned)(size*(float)SH_DB1);k.lb2=(unsigned)(size*(float)SH_DB2);
    k.ta1=(k.la1*11u)>>4;k.tb1=(k.lb1*3u)>>2;k.ta2=(k.la2*13u)>>4;k.tb2=(k.lb2*11u)>>4;
    /* After a reset the ring holds another effect's words: clear both rings in pieces over
     * the first 1,024 samples (16 blocks, 23 ms; 11 32-bit words per sample, so the block
     * and sample entries finish together), silent wet meanwhile. */
    if(hq!=s->hq){s->hq=hq;s->clear=0;}   /* QUALITY changed: clear again (23 ms without wet) */
    if(s->clear<1024u){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>1024u)c=1024u;
        b=s->clear*11u;e=c*11u;if(e>SH_WORDS_HQ/2u)e=SH_WORDS_HQ/2u;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    /* Half rate (22,050 Hz, frost_dr_*): the octave runs every step; the tank every second
     * step on the pair's mean, its output and branch ends interpolated linearly back. */
    {float z[3],zo[6],za0=s->lp[9],za1=s->lp[10],lfo[4],uh=s->uh,ol=s->ol,pl=s->pl,os=s->os,sl=s->sl,sw=s->sw,sv=s->sv;unsigned t=s->n,t2=s->n2,ph=s->ph,j;
     int16_t *b=m->line.pcm,*h=m->line.pcm+SH_RING;FrostDelayRate rt=m->rate;
     float *sd=frost_side,sp=rt.b[0];unsigned sq=frost_side_pos;
    for(j=0;j<3u;++j)z[j]=s->lp[j];
    for(j=0;j<6u;++j)zo[j]=s->lp[3u+j];
    lfo[0]=s->lfo;lfo[1]=s->dir;lfo[2]=s->lfo2;lfo[3]=s->dir2;
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float pin;
            /* anti-alias before the tank's pair mean (11,025 Hz): two poles at 5 kHz, so the
             * guitar's 5.5..11 kHz no longer folds back as inharmonic ringing */
            za0+=k.ain*(u-za0);za1+=k.ain*(za0-za1);u=za1;
            if(ph){float pn,ps,o=shimmer_tank(b,hq,z,lfo,t,0.5f*(uh+u),k.sh*os,&k,&pn,&ps);++t;os=0.0f;
                   wet=0.5f*(ol+o);ol=o;pin=0.5f*(pl+pn);pl=pn;sw=0.5f*(sl+ps);sl=ps;}
            else{wet=ol;uh=u;pin=pl;sw=sl;}
            ph^=1u;
            wet+=shimmer_oct(h,hq,zo,t2,pin,&k,&os,st,&sv,lfo[2]);
            sv+=sw;
            if(hq)sh_hq_out(b,t2,&wet,&sv,st,lfo[0]);   /* HQ: two more allpasses on the wet */
            ++t2;
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only): band-limited by the tank (under 5.5 kHz), so linear
         * interpolation to 44.1 kHz is enough; left + right stays the mono output */
        if(st){float v=odd?0.5f*(sp+sv):sv;sp=sv;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}rt.b[0]=sp;
    m->rate=rt;s->n=t;s->n2=t2;s->ph=ph;s->uh=uh;s->ol=ol;s->pl=pl;s->os=os;s->sl=sl;s->sw=sw;s->sv=sv;
    s->lfo=lfo[0];s->dir=lfo[1];s->lfo2=lfo[2];s->dir2=lfo[3];
    for(j=0;j<3u;++j)s->lp[j]=z[j];
    for(j=0;j<6u;++j)s->lp[3u+j]=zo[j];
    s->lp[9]=za0;s->lp[10]=za1;}
}
FROST_NOINLINE FROST_OVL(shimmer) float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
