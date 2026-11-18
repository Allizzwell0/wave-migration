#include "soft_i2c.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {uint32_t now;int scl,sda,stuck;int bits[100],nb,idx;int rises[128],nr;} mock;
static void sc(void *ctx,int release){mock *m=ctx;if(release&&!m->scl&&!m->stuck)m->rises[m->nr++]=m->sda;m->scl=release&&!m->stuck;}
static void sd(void *ctx,int release){((mock*)ctx)->sda=release;}
static int read_sc(void *ctx){return ((mock*)ctx)->scl;}
static int read_sd(void *ctx){mock *m=ctx;return m->idx<m->nb?m->bits[m->idx++]:m->sda;}
static void delay(void *ctx,uint32_t us){((mock*)ctx)->now+=us;}
static uint32_t now(void *ctx){return ((mock*)ctx)->now;}
static swi_bus bus(mock *m){swi_bus b={m,sc,sd,read_sc,read_sd,delay,now,5,50};return b;}
static void bit(mock *m,int x){m->bits[m->nb++]=x;}
static int byte_from_rises(mock *m,int start){int out=0;for(int i=0;i<8;i++)out=(out<<1)|m->rises[start+i];return out;}
static void reset(mock *m){memset(m,0,sizeof(*m));m->scl=m->sda=1;m->now=0xffffff00u;}
int main(void){
    mock m;reset(&m);bit(&m,1);bit(&m,0);bit(&m,0);bit(&m,1);
    swi_bus b=bus(&m);assert(swi_write_cmd(&b,0x76,0x4a)==SWI_OK);
    assert(m.idx==m.nb&&m.scl&&m.sda&&m.nr==19);
    assert(byte_from_rises(&m,0)==0xec&&byte_from_rises(&m,9)==0x4a);
    puts("Software I2C write 0x76 -> 0xEC, command 0x4A, ACK/STOP and timer wrap: PASS");

    reset(&m);int head[]={1,0,0,1,1,0};for(size_t i=0;i<sizeof(head)/sizeof(head[0]);i++)bit(&m,head[i]);
    uint8_t value[3]={0x12,0x34,0x56};
    for(int n=0;n<3;n++)for(int shift=7;shift>=0;shift--)bit(&m,(value[n]>>shift)&1);
    bit(&m,1);b=bus(&m);uint8_t out[3]={0};
    assert(swi_read_cmd(&b,0x76,0x00,out,3)==SWI_OK&&memcmp(out,value,3)==0);
    assert(m.idx==m.nb&&m.scl&&m.sda&&m.nr==56);
    assert(byte_from_rises(&m,19)==0xed&&m.rises[36]==0&&m.rises[45]==0&&m.rises[54]==1);
    puts("Software I2C scripted 24-bit read, ACK/NACK/STOP: PASS");

    reset(&m);bit(&m,1);bit(&m,1);bit(&m,1);b=bus(&m);
    assert(swi_write_cmd(&b,0x76,0x4a)==SWI_NACK);puts("Address NACK propagated: PASS");
    reset(&m);m.stuck=1;m.scl=0;b=bus(&m);assert(swi_write_cmd(&b,0x76,0x4a)==SWI_TIMEOUT);
    assert((uint32_t)(m.now-0xffffff00u)>=50);puts("Stuck SCL times out with running clock: PASS");
    reset(&m);bit(&m,0);b=bus(&m);assert(swi_write_cmd(&b,0x76,0x4a)==SWI_BUSY);
    puts("Stuck SDA on start detected: PASS");return 0;
}
