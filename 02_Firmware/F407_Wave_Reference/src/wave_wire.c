#include "wave_wire.h"
#include <string.h>
static void little(uint8_t *p,uint64_t n,unsigned bytes){for(unsigned i=0;i<bytes;i++){*p++=(uint8_t)n;n>>=8;}}
static uint16_t crc16(const uint8_t *p,size_t len){uint16_t c=0xffffu;while(len--){c^=(uint16_t)((uint16_t)*p++<<8);for(int b=0;b<8;b++){c=(uint16_t)((c&0x8000u)?((uint32_t)c<<1)^0x1021u:((uint32_t)c<<1));}}return c;}
size_t wave_frame(uint8_t *p,size_t cap,const wave_acq *w,const uint8_t *ids,uint16_t node,uint64_t t){
    if(!p||!w||!ids||!w->count||w->count>WAVE_MAX_SENSORS||!wave_round_done(w))return 0;
    size_t len=23u+26u*w->count;if(cap<len)return 0;
    uint32_t mask=0;
    for(uint8_t i=0;i<w->count;i++){
        if(!ids[i]||ids[i]>WAVE_MAX_SENSORS||(mask&(1u<<ids[i])))return 0;
        mask|=1u<<ids[i];
    }
    p[0]=0xa5;p[1]=0x5a;p[2]=1;p[3]=1;little(p+4,1u+26u*w->count,2);
    little(p+6,node,2);little(p+8,w->sequence,4);little(p+12,t,8);p[20]=w->count;
    for(uint8_t i=0;i<w->count;i++){
        const wave_channel *c=&w->channel[i];uint8_t *r=p+21+26u*i;
        r[0]=ids[i];r[1]=c->status;
        if(c->state!=CH_DONE||(c->status&(WAVE_D1_VALID|WAVE_D2_VALID))!=(WAVE_D1_VALID|WAVE_D2_VALID)){
            r[1]&=(uint8_t)~(WAVE_D1_VALID|WAVE_D2_VALID);memset(r+2,0,24);continue; /* no stale values */
        }
        little(r+2,(uint32_t)(c->t_d1_done_us-w->round_start_us),4);
        little(r+6,(uint32_t)(c->t_d2_done_us-w->round_start_us),4);
        little(r+10,c->d1,4);little(r+14,c->d2,4);little(r+18,(uint32_t)c->value.pressure_pa,4);
        little(r+22,(uint32_t)c->value.temperature_milli_c,4);
    }
    little(p+len-2,crc16(p+2,len-4),2);return len;
}
uint8_t wave_can_fragment(const uint8_t *frame,size_t len,uint8_t tag,uint8_t index,uint8_t out[8]){
    size_t start=(size_t)index*6u;if(!frame||!out||!len||len>WAVE_FRAME_MAX||start>=len)return 0;
    size_t n=len-start;if(n>6u)n=6u;
    memset(out,0,8);out[0]=tag;out[1]=(uint8_t)(index|((start+n==len)?0x80u:0));
    memcpy(out+2,frame+start,n);return (uint8_t)(2u+n);
}
