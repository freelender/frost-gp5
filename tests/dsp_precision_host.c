#include <string.h>
#include "../effects/common/frost_dsp.c"
#include "../effects/common/amp_clip.h"
#include "../effects/fcm/fcm_iir.c"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
API float dp_sat(float x){return FCMI_SAT(x,1.0f,1.0f,1.0f,1.0f);}
API float dp_germanium(float x,float p){float z[1]={p};return frost_germanium_clip_aa(z,x);}
API void dp_biased_pair(float *x,float bias)
{float b2=bias*bias;frost_amp_clip2b(x,x+1,bias,27.0f+9.0f*b2,bias*(27.0f+b2));}
API void dp_fcm(const float *h,const float *x,float *y,unsigned n,unsigned chunk)
{
    FcmiModel m={0};FcmiState s;unsigned i;
    m.gain=1.0f;m.Ap[0]=.8f;m.An[0]=.6f;m.Kp[0]=3.0f;m.Kn[0]=2.1f;
    m.Ap[1]=.7f;m.An[1]=.9f;m.Kp[1]=1.2f;m.Kn[1]=1.3f;
    for(i=0;i<20;++i)m.aa[i]=h[i];fcmi_reset(&s,&m);
    for(i=0;i<n;i+=chunk){unsigned k=n-i<chunk?n-i:chunk;fcmi_process(&s,x+i,y+i,k);}
}
/* QUALITY LITE: the same two stages at 1x with antiderivative anti-aliasing. */
API void dp_fcm_lite(const float *x,float *y,unsigned n,unsigned chunk)
{
    FcmiModel m={0};FcmiState s;unsigned i;
    m.gain=1.0f;m.Ap[0]=.8f;m.An[0]=.6f;m.Kp[0]=3.0f;m.Kn[0]=2.1f;
    m.Ap[1]=.7f;m.An[1]=.9f;m.Kp[1]=1.2f;m.Kn[1]=1.3f;
    fcmi_reset(&s,&m);fcmi_set_lite(&s,1u);
    for(i=0;i<n;i+=chunk){unsigned k=n-i<chunk?n-i:chunk;fcmi_process(&s,x+i,y+i,k);}
}
