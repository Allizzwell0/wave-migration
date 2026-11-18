#include "soft_i2c.h"

static int valid(swi_bus *b) {
    return b&&b->scl&&b->sda&&b->read_scl&&b->read_sda&&b->delay_us&&b->now_us
        &&b->half_period_us&&b->stretch_timeout_us;
}
static void wait_half(swi_bus *b){b->delay_us(b->ctx,b->half_period_us);}
static swi_status clock_high(swi_bus *b){
    uint32_t t=b->now_us(b->ctx);b->scl(b->ctx,1);
    while(!b->read_scl(b->ctx)){
        if ((uint32_t)(b->now_us(b->ctx)-t)>=b->stretch_timeout_us)return SWI_TIMEOUT;
        b->delay_us(b->ctx,1);
    }
    return SWI_OK;
}
static swi_status start(swi_bus *b){
    b->sda(b->ctx,1);swi_status s=clock_high(b);if(s!=SWI_OK)return s;
    wait_half(b);if(!b->read_sda(b->ctx))return SWI_BUSY;
    b->sda(b->ctx,0);wait_half(b);b->scl(b->ctx,0);return SWI_OK;
}
static swi_status stop(swi_bus *b){
    b->scl(b->ctx,0);b->sda(b->ctx,0);wait_half(b);
    swi_status s=clock_high(b);wait_half(b);b->sda(b->ctx,1);wait_half(b);
    if(s!=SWI_OK)return s;
    return b->read_sda(b->ctx)?SWI_OK:SWI_BUSY;
}
static swi_status write_byte(swi_bus *b,uint8_t data){
    for (uint8_t bit=0x80;bit;bit>>=1){
        b->sda(b->ctx,(data&bit)!=0);wait_half(b);
        swi_status s=clock_high(b);if(s!=SWI_OK)return s;
        wait_half(b);b->scl(b->ctx,0);
    }
    b->sda(b->ctx,1);wait_half(b);
    swi_status s=clock_high(b);if(s!=SWI_OK)return s;
    wait_half(b);int ack=!b->read_sda(b->ctx);b->scl(b->ctx,0);
    return ack?SWI_OK:SWI_NACK;
}
static swi_status read_byte(swi_bus *b,uint8_t *out,int send_ack){
    uint8_t value=0;b->sda(b->ctx,1);
    for(int i=0;i<8;i++){
        wait_half(b);swi_status s=clock_high(b);if(s!=SWI_OK)return s;
        wait_half(b);value=(uint8_t)((value<<1)|(b->read_sda(b->ctx)?1:0));
        b->scl(b->ctx,0);
    }
    b->sda(b->ctx,send_ack?0:1);wait_half(b);
    swi_status s=clock_high(b);if(s!=SWI_OK)return s;
    wait_half(b);b->scl(b->ctx,0);b->sda(b->ctx,1);*out=value;return SWI_OK;
}
static swi_status finish(swi_bus *b,swi_status s){
    swi_status end=stop(b);return s==SWI_OK?end:s;
}
swi_status swi_write_cmd(swi_bus *b,uint8_t addr,uint8_t cmd){
    if(!valid(b)||addr>0x7f)return SWI_PARAM;
    swi_status s=start(b);if(s!=SWI_OK){b->scl(b->ctx,1);b->sda(b->ctx,1);return s;}
    s=write_byte(b,(uint8_t)(addr<<1));if(s==SWI_OK)s=write_byte(b,cmd);
    return finish(b,s);
}
swi_status swi_read_cmd(swi_bus *b,uint8_t addr,uint8_t cmd,uint8_t *dst,size_t n){
    if(!valid(b)||addr>0x7f||!dst||!n)return SWI_PARAM;
    swi_status s=swi_write_cmd(b,addr,cmd);if(s!=SWI_OK)return s;
    s=start(b);if(s!=SWI_OK){b->scl(b->ctx,1);b->sda(b->ctx,1);return s;}
    s=write_byte(b,(uint8_t)((addr<<1)|1));
    for(size_t i=0;s==SWI_OK&&i<n;i++)s=read_byte(b,&dst[i],i+1<n);
    return finish(b,s);
}
