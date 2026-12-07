/* AMP/FCM record transfer, DSP side (firmware/protocol/fcm_wire.h).
 * Command handler only: runs in the DSP main loop between audio blocks, never
 * in fw_process. Not overlay code (the overlay may not be loaded). No
 * allocation; the one record buffer is frost_fcm_rx (fcm_effect.c). */
#include "fcm_effect.h"
#include "../../firmware/protocol/fcm_wire.h"
#include "../../engine/hot_code.h"
typedef char frost_fcm_record_bytes[sizeof(FrostFcmRecord)==FROST_FCM_RECORD_BYTES?1:-1];
uint32_t frost_fcm_crc32(const void *data,unsigned bytes)
{
    const uint8_t *b=(const uint8_t *)data;uint32_t c=0xffffffffu;unsigned i,k;
    for(i=0;i<bytes;++i){c^=b[i];for(k=0;k<8u;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}
    return ~c;
}
void frost_fcm_rx_init(void)
{frost_fcm_rx.state=FROST_FCM_RX_EMPTY;frost_fcm_rx.index=frost_fcm_rx.crc=frost_fcm_rx.next=0;}
FROST_XCODE_TAIL static int frost_fcm_finite(float x)
{union{float f;uint32_t u;} v;v.f=x;return (v.u&0x7f800000u)!=0x7f800000u;}
/* A cascade the kernel can run: every coefficient finite, each used section's
 * poles strictly inside the unit circle (stability triangle of
 * 1 + a1 z^-1 + a2 z^-2). Comparisons are written so NaN fails them. */
FROST_XCODE_TAIL static int frost_fcm_cascade_valid(const FcmiBiquad *q,unsigned used)
{
    unsigned k;
    if(used>FCMI_MAX_SOS)return 0;
    for(k=0;k<FCMI_MAX_SOS;++k){
        const float a1=q[k].a1,a2=q[k].a2;
        if(!frost_fcm_finite(q[k].b0) || !frost_fcm_finite(q[k].b1) || !frost_fcm_finite(q[k].b2) ||
           !frost_fcm_finite(a1) || !frost_fcm_finite(a2))return 0;
        if(k<used && !(a2<1.0f && a2>-1.0f && a1<1.0f+a2 && -a1<1.0f+a2))return 0;
    }
    return 1;
}
/* Value checks at COMMIT (cold, dsp-data flash; never on the audio path). A
 * CRC only proves the bytes arrived as written: the converter's own record can
 * still describe an unusable model. Rejects section counts above
 * FCMI_MAX_SOS, any non-finite value, an unstable filter section, a negative
 * saturation level/knee (Ap An Kp Kn < 0 makes the exponential grow without
 * bound) and an envelope rate outside 0..1. The browser applies the same rules
 * (web/pedal.js checkRecord); the converter's output always passes them. */
FROST_XCODE_TAIL int frost_fcm_model_valid(const FcmiModel *m)
{
    unsigned i;
    if(!frost_fcm_cascade_valid(m->pre,m->n_pre) || !frost_fcm_cascade_valid(m->mid,m->n_mid) ||
       !frost_fcm_cascade_valid(m->post,m->n_post) || !frost_fcm_finite(m->gain) ||
       !(m->env_a>=0.0f && m->env_a<=1.0f))return 0;
    for(i=0;i<FCMI_STAGES;++i)
        if(!(m->Ap[i]>=0.0f) || !(m->An[i]>=0.0f) || !(m->Kp[i]>=0.0f) || !(m->Kn[i]>=0.0f) ||
           !frost_fcm_finite(m->Ap[i]) || !frost_fcm_finite(m->An[i]) || !frost_fcm_finite(m->Kp[i]) ||
           !frost_fcm_finite(m->Kn[i]) || !frost_fcm_finite(m->env_k[i]))return 0;
    for(i=0;i<FCMI_AA;++i)if(!frost_fcm_finite(m->aa[i]))return 0;
    return 1;
}
/* COMMIT verdict for a complete record: BAD_CHECKSUM, BAD_VALUE or APPLIED.
 * Kept out of frost_fcm_command so that function keeps its DSP-flash size. */
FROST_XCODE_TAIL uint32_t frost_fcm_commit_status(const FrostFcmRecord *r,uint32_t crc)
{
    if(r->crc32!=crc || frost_fcm_crc32(r,(unsigned)(sizeof(*r)-sizeof(r->crc32)))!=crc)return FROST_SLOT_BAD_CHECKSUM;
    return frost_fcm_model_valid(&r->model)?FROST_SLOT_APPLIED:FROST_SLOT_BAD_VALUE;
}
void frost_fcm_command(const uint8_t *p,unsigned n,uint8_t *reply)
{
    FrostFcmRx *r=&frost_fcm_rx;uint32_t token=0,status=FROST_SLOT_BAD_FRAME,v[7]={0};unsigned i;
    if(p && n>=12)token=frost_wire_get32(p+8);
    if(p && n>=FROST_FCM_REQUEST_BYTES && p[0]==(FROST_FCM_COMMAND&255u) && p[1]==(FROST_FCM_COMMAND>>8) &&
       (unsigned)(p[2]|(p[3]<<8))==n){
        for(i=0;i<7;++i)v[i]=frost_wire_get32(p+4+4*i);
        /* v: version, token, op, index, crc, offset, count */
        if(v[0]!=FROST_FCM_VERSION)status=FROST_SLOT_BAD_VERSION;
        else if(!v[1])status=FROST_SLOT_BAD_REQUEST_ID;
        else if(v[2]>FROST_FCM_CLEAR)status=FROST_SLOT_BAD_OPERATION;
        else if(v[6]>FROST_FCM_CHUNK_WORDS || n!=FROST_FCM_REQUEST_BYTES+4u*v[6] || (v[2]!=FROST_FCM_WRITE && v[6]))status=FROST_SLOT_BAD_FRAME;
        else if(v[2]==FROST_FCM_STATUS)status=FROST_SLOT_APPLIED;
        else if(v[2]==FROST_FCM_CLEAR){
            if(r->state!=FROST_FCM_RX_EMPTY){frost_fcm_rx_init();++r->epoch;}
            status=FROST_SLOT_APPLIED;
        }
        else if(v[3]>=FROST_FCM_MODELS || !v[4])status=FROST_SLOT_BAD_VALUE;
        else if(v[2]==FROST_FCM_BEGIN){
            /* Receiving overwrites the buffer: nothing is held until COMMIT
             * (the AMP block keeps playing its own copy meanwhile). */
            r->state=FROST_FCM_RX_RECEIVING;r->index=v[3];r->crc=v[4];r->next=0;status=FROST_SLOT_APPLIED;
        }
        else if(v[2]==FROST_FCM_WRITE){
            if(r->state!=FROST_FCM_RX_RECEIVING || r->index!=v[3] || r->crc!=v[4])status=FROST_SLOT_BAD_SESSION;
            else if(!v[6] || v[5]>FROST_FCM_RECORD_WORDS || v[6]>FROST_FCM_RECORD_WORDS-v[5])status=FROST_SLOT_BAD_OFFSET;
            else if(v[5]+v[6]<=r->next)status=FROST_SLOT_REPLAYED;   /* already have these words */
            else if(v[5]!=r->next)status=FROST_SLOT_BAD_OFFSET;
            else {
                uint32_t *w=(uint32_t *)(void *)&r->rec;
                for(i=0;i<v[6];++i)w[v[5]+i]=frost_wire_get32(p+FROST_FCM_REQUEST_BYTES+4u*i);
                r->next+=v[6];status=FROST_SLOT_APPLIED;
            }
        }
        else { /* COMMIT */
            if(r->state==FROST_FCM_RX_HELD && r->index==v[3] && r->crc==v[4])status=FROST_SLOT_REPLAYED;
            else if(r->state!=FROST_FCM_RX_RECEIVING || r->index!=v[3] || r->crc!=v[4])status=FROST_SLOT_BAD_SESSION;
            else if(r->next!=FROST_FCM_RECORD_WORDS)status=FROST_SLOT_INCOMPLETE;
            else if((status=frost_fcm_commit_status(&r->rec,v[4]))!=FROST_SLOT_APPLIED){
                frost_fcm_rx_init();
#if defined(__arm__) && defined(GP5_FIRMWARE)
                /* Keeps this function at its beta.1 size (0x30c bytes): a size change
                 * moves every later DSP-flash function (reverb, audio_poll, resp_main),
                 * and such moves have cost 7-19k cycles per block on the pedal. Runs
                 * only for a refused record. */
                __asm__ volatile(".rept 20\n\tnop\n\t.endr");
#endif
            }
            else {r->state=FROST_FCM_RX_HELD;++r->epoch;}
        }
    }
    for(i=0;i<FROST_FCM_REPLY_BYTES;++i)reply[i]=0;
    reply[0]=(uint8_t)FROST_FCM_COMMAND;reply[1]=(uint8_t)(FROST_FCM_COMMAND>>8);reply[2]=FROST_FCM_REPLY_BYTES;
    frost_wire_put32(reply+4,FROST_FCM_VERSION);frost_wire_put32(reply+8,token);frost_wire_put32(reply+12,status);
    frost_wire_put32(reply+16,r->state==FROST_FCM_RX_HELD?r->index:UINT32_MAX);
    frost_wire_put32(reply+20,r->state==FROST_FCM_RX_HELD?r->crc:0u);
    frost_wire_put32(reply+24,r->state);frost_wire_put32(reply+28,r->index);frost_wire_put32(reply+32,r->crc);
    frost_wire_put32(reply+36,r->next);frost_wire_put32(reply+40,r->epoch);
}
