#include "wave_wire.h"
#include <stdio.h>
#include <assert.h>
static void hex(const uint8_t *p,size_t n){for(size_t i=0;i<n;i++)printf("%02x",p[i]);puts("");}
int main(void){for(unsigned n=1;n<=WAVE_MAX_SENSORS;n++){
    wave_acq w={0};uint8_t ids[]={1,2,3,4,5,6},buf[WAVE_FRAME_MAX];w.active=1;w.count=(uint8_t)n;w.round_start_us=0xfffffff0u;w.sequence=0x10203u;
    for(unsigned i=0;i<n;i++){wave_channel *c=&w.channel[i];c->state=CH_DONE;c->status=35;c->t_d1_done_us=w.round_start_us+27+i;c->t_d2_done_us=w.round_start_us+19100u+i;
        c->d1=4958179u+i;c->d2=6815414u+i;c->value.pressure_pa=100000+(int)i;c->value.temperature_milli_c=-5321+(int)i;}
    if(n==5){w.channel[2].state=CH_FAULT;w.channel[2].status=40;}
    size_t len=wave_frame(buf,sizeof buf,&w,ids,42,0x1fffffff0ULL);assert(len==23+26*n);printf("F ");hex(buf,len);
    assert(wave_frame(buf,len-1,&w,ids,42,42)==0);
    for(unsigned j=0;;j++){uint8_t d[8];uint8_t c=wave_can_fragment(buf,len,(uint8_t)w.sequence,(uint8_t)j,d);if(!c)break;printf("C ");hex(d,c);}
}}
