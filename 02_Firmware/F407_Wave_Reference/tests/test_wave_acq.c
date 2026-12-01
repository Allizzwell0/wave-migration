#include "wave_acq.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t t,started[WAVE_MAX_SENSORS];int stage[WAVE_MAX_SENSORS],early_read,bad_crc_channel,nack_channel;
    uint16_t prom[WAVE_MAX_SENSORS][8];
    unsigned absent;
} fake;
static uint32_t now(void *ctx){return ((fake*)ctx)->t;}
static int write_cmd(void *ctx,uint8_t ch,uint8_t addr,uint8_t cmd){
    fake *f=ctx;assert(ch<WAVE_MAX_SENSORS&&addr==0x76);f->t+=300;
    if(f->absent & (1u<<ch)) return -1;
    if(cmd==0x1e){f->stage[ch]=0;return 0;}
    if(f->nack_channel==ch&&cmd==0x4a)return -1;
    if(cmd==0x4a)f->stage[ch]=1;else if(cmd==0x5a)f->stage[ch]=2;else return -1;
    f->started[ch]=f->t;return 0;
}
static int read_cmd(void *ctx,uint8_t ch,uint8_t addr,uint8_t cmd,uint8_t *d,uint8_t len){
    fake *f=ctx;assert(ch<WAVE_MAX_SENSORS&&addr==0x76);
    if(cmd>=0xa0&&cmd<=0xac){
        assert(len==2);uint16_t p=f->prom[ch][(cmd-0xa0)/2];d[0]=(uint8_t)(p>>8);d[1]=(uint8_t)p;f->t+=400;return 0;
    }
    assert(cmd==0&&len==3);
    if((uint32_t)(f->t-f->started[ch])<18080)f->early_read++;
    uint32_t v=f->stage[ch]==1?4958179u:6815414u;
    d[0]=(uint8_t)(v>>16);d[1]=(uint8_t)(v>>8);d[2]=(uint8_t)v;f->t+=400;return 0;
}
static void setup(fake *f,int bad_crc,int nack){
    memset(f,0,sizeof(*f));f->t=0xffff0000u;f->bad_crc_channel=bad_crc;f->nack_channel=nack;
    uint16_t ref[8]={0,34982,36352,20328,22354,26646,26146,0};
    for(int i=0;i<WAVE_MAX_SENSORS;i++){
        memcpy(f->prom[i],ref,sizeof(ref));f->prom[i][1]+=(uint16_t)(50*i);
        f->prom[i][0]=(uint16_t)(ms5837_crc4(f->prom[i])<<12);
    }
    if(bad_crc>=0)f->prom[bad_crc][3]^=1;
}
static void initialize(wave_acq *w,fake *f){
    wave_io io={f,now,write_cmd,read_cmd};assert(wave_init(w,io,5)==0);
    int ticks=0;while(!wave_init_done(w)&&ticks++<300){wave_poll(w);f->t+=1000;}
    assert(wave_init_done(w));
}
static void test_happy(void){
    fake f;wave_acq w;setup(&f,-1,-1);initialize(&w,&f);
    for(int i=0;i<5;i++)assert(w.channel[i].state==CH_READY);
    uint32_t round_start=f.t;assert(wave_start_round(&w)==0);
    int ticks=0;while(!wave_round_done(&w)&&ticks++<100){wave_poll(&w);f.t+=1000;}
    assert(wave_round_done(&w)&&!f.early_read);
    for(int i=0;i<5;i++){
        wave_channel *c=&w.channel[i];assert(c->state==CH_DONE&&(c->status&3)==3);
        assert(c->d1==4958179&&c->d2==6815414);
        if(i)assert(c->value.pressure_pa!=w.channel[i-1].value.pressure_pa);
    }
    printf("5 channels: completed in %u us with independent PROM, timer wrap and no early ADC reads\n",(uint32_t)(f.t-round_start));
    assert((uint32_t)(f.t-round_start)<50000);assert(wave_consume_round(&w)==0);
}
static void test_faults(void){
    fake f;wave_acq w;setup(&f,2,4);initialize(&w,&f);
    assert(w.channel[2].state==CH_FAULT&&(w.channel[2].status&WAVE_PROM_ERROR));
    assert(wave_start_round(&w)==0);
    int ticks=0;while(!wave_round_done(&w)&&ticks++<100){wave_poll(&w);f.t+=1000;}
    assert(wave_round_done(&w));
    assert(w.channel[4].state==CH_FAULT&&(w.channel[4].status&WAVE_IO_ERROR));
    for(int i=0;i<4;i++)if(i!=2)assert((w.channel[i].status&3)==3);
    assert((w.channel[2].status&3)==0&&(w.channel[4].status&3)==0);
    assert(!f.early_read);assert(wave_consume_round(&w)==0);
    printf("CRC/NACK isolation: 3 healthy channels succeeded; 2 invalid; PASS\n");
}
static void test_six_port_recovery(void){
    fake f; wave_acq w;
    setup(&f,-1,-1);
    f.absent=0x37; /* Only IIC4 is populated to begin with. */
    wave_io io={&f,now,write_cmd,read_cmd};
    assert(wave_init(&w,io,6)==0);
    for(int round=0; round<2; round++){
        for(int i=0; !wave_init_done(&w) && i<100; i++){wave_poll(&w);f.t+=1000;}
        assert(wave_start_round(&w)==0);
        for(int i=0; !wave_round_done(&w) && i<100; i++){wave_poll(&w);f.t+=1000;}
        assert(wave_round_done(&w));
        wave_retry_faults(&w); /* A complete but unconsumed round is still active. */
        for(int i=0; i<5; i++)
            assert(w.channel[i].state==(i==3 ? CH_DONE : CH_FAULT));
        assert(w.channel[5].state==(round ? CH_DONE : CH_FAULT));
        assert(wave_consume_round(&w)==0);
        if(round==0){
            f.absent &= ~(1u<<5); /* Connect a second probe to IIC6. */
            wave_retry_faults(&w);
            assert(w.channel[3].state==CH_READY);
            assert(w.channel[5].state==CH_RESET && w.channel[5].status==0);
        }
    }
    assert(w.channel[5].status==(WAVE_UNSYNCED|WAVE_D1_VALID|WAVE_D2_VALID));
    puts("Six numbered channels: failed socket recovers with fresh PROM and valid ADC results PASS");
}
int main(void){test_happy();test_faults();test_six_port_recovery();return 0;}
