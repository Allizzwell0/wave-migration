#include "wave_acq.h"
#include <string.h>

#define ADDR7 0x76u
/* Conversion finished before reads: 18.08 ms max plus 0.92 ms margin. */
#define RESET_US 10000u
#define CONV_US 19000u
static bool due(uint32_t now,uint32_t deadline){return (uint32_t)(now-deadline)<UINT32_C(0x80000000);}
static uint32_t read24(const uint8_t b[3]){return ((uint32_t)b[0]<<16)|((uint32_t)b[1]<<8)|b[2];}
static void fail(wave_channel *c,uint8_t error){c->status|=error;c->state=CH_FAULT;}
int wave_init(wave_acq *w,wave_io io,uint8_t count){
    if(!w||!io.now_us||!io.write_cmd||!io.read_cmd||count==0||count>WAVE_MAX_SENSORS)return -1;
    memset(w,0,sizeof(*w));w->io=io;w->count=count;w->reset_wait_us=RESET_US;w->conversion_wait_us=CONV_US;
    for(uint8_t i=0;i<count;i++)w->channel[i].state=CH_RESET;
    return 0;
}
void wave_poll(wave_acq *w){
    if(!w)return;
    for(uint8_t i=0;i<w->count;i++){
        wave_channel *c=&w->channel[i];uint8_t b[3];uint32_t now=w->io.now_us(w->io.ctx);
        switch(c->state){
        case CH_RESET:
            if(w->io.write_cmd(w->io.ctx,i,ADDR7,0x1e)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->deadline_us=w->io.now_us(w->io.ctx)+w->reset_wait_us;c->state=CH_WAIT_RESET;break;
        case CH_WAIT_RESET:
            if(due(now,c->deadline_us)){c->prom_index=0;c->state=CH_READ_PROM;}break;
        case CH_READ_PROM:
            if(w->io.read_cmd(w->io.ctx,i,ADDR7,(uint8_t)(0xa0+2*c->prom_index),b,2)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->prom[c->prom_index]=(uint16_t)(((uint16_t)b[0]<<8)|b[1]);
            if(++c->prom_index==7){
                c->prom[7]=0;
                if(!ms5837_prom_crc_ok(c->prom))fail(c,WAVE_PROM_ERROR);else c->state=CH_READY;
            }break;
        case CH_START_D1:
            if(w->io.write_cmd(w->io.ctx,i,ADDR7,0x4a)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->t_d1_done_us=w->io.now_us(w->io.ctx);
            c->deadline_us=c->t_d1_done_us+w->conversion_wait_us;c->state=CH_WAIT_D1;break;
        case CH_WAIT_D1:
            if(!due(now,c->deadline_us))break;
            if(w->io.read_cmd(w->io.ctx,i,ADDR7,0x00,b,3)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->d1=read24(b);if(!c->d1||c->d1==0xffffffu){fail(c,WAVE_IO_ERROR);break;}
            c->state=CH_START_D2;break;
        case CH_START_D2:
            if(w->io.write_cmd(w->io.ctx,i,ADDR7,0x5a)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->t_d2_done_us=w->io.now_us(w->io.ctx);
            c->deadline_us=c->t_d2_done_us+w->conversion_wait_us;c->state=CH_WAIT_D2;break;
        case CH_WAIT_D2:
            if(!due(now,c->deadline_us))break;
            if(w->io.read_cmd(w->io.ctx,i,ADDR7,0x00,b,3)!=0){fail(c,WAVE_IO_ERROR);break;}
            c->d2=read24(b);
            if(!ms5837_30ba_compensate(&c->prom[1],c->d1,c->d2,true,&c->value)){fail(c,WAVE_IO_ERROR);break;}
            c->status|=WAVE_D1_VALID|WAVE_D2_VALID;c->state=CH_DONE;break;
        case CH_READY:case CH_FAULT:case CH_DONE:break;
        }
    }
}
bool wave_init_done(const wave_acq *w){
    if(!w)return false;
    for(uint8_t i=0;i<w->count;i++)if(w->channel[i].state!=CH_READY&&w->channel[i].state!=CH_FAULT)return false;
    return true;
}
int wave_start_round(wave_acq *w){
    if(!w||w->active||!wave_init_done(w))return -1;
    w->active=true;w->round_start_us=w->io.now_us(w->io.ctx);w->sequence++;
    for(uint8_t i=0;i<w->count;i++){
        wave_channel *c=&w->channel[i];
        if(c->state==CH_READY){c->status=WAVE_UNSYNCED;c->d1=c->d2=0;c->t_d1_done_us=c->t_d2_done_us=0;
            memset(&c->value,0,sizeof(c->value));c->state=CH_START_D1;}
        else c->status|=WAVE_UNSYNCED;
    }
    return 0;
}
bool wave_round_done(const wave_acq *w){
    if(!w||!w->active)return false;
    for(uint8_t i=0;i<w->count;i++)if(w->channel[i].state!=CH_DONE&&w->channel[i].state!=CH_FAULT)return false;
    return true;
}
int wave_consume_round(wave_acq *w){
    if(!wave_round_done(w))return -1;
    for(uint8_t i=0;i<w->count;i++)if(w->channel[i].state==CH_DONE)w->channel[i].state=CH_READY;
    w->active=false;return 0;
}
void wave_retry_faults(wave_acq *w){
    if(!w || w->active) return;
    for(uint8_t i=0; i<w->count; i++){
        if(w->channel[i].state == CH_FAULT)
            w->channel[i] = (wave_channel){.state = CH_RESET};
    }
}
