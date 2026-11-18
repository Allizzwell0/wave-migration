#include "f407_hal_adapter.h"
static void scl(void *ctx,int release){f407_bus_pins *p=ctx;HAL_GPIO_WritePin(p->scl_port,p->scl_pin,release?GPIO_PIN_SET:GPIO_PIN_RESET);}
static void sda(void *ctx,int release){f407_bus_pins *p=ctx;HAL_GPIO_WritePin(p->sda_port,p->sda_pin,release?GPIO_PIN_SET:GPIO_PIN_RESET);}
static int read_scl(void *ctx){f407_bus_pins *p=ctx;return HAL_GPIO_ReadPin(p->scl_port,p->scl_pin)==GPIO_PIN_SET;}
static int read_sda(void *ctx){f407_bus_pins *p=ctx;return HAL_GPIO_ReadPin(p->sda_port,p->sda_pin)==GPIO_PIN_SET;}
static uint32_t now_pins(void *ctx){f407_bus_pins *p=ctx;return __HAL_TIM_GET_COUNTER(p->timer_1mhz);}
static void delay_pins(void *ctx,uint32_t us){uint32_t t=now_pins(ctx);while((uint32_t)(now_pins(ctx)-t)<us){}}
int f407_bind_swi(swi_bus *b,f407_bus_pins *p){
    if(!b||!p||!p->scl_port||!p->sda_port||!p->scl_pin||!p->sda_pin||!p->timer_1mhz)return -1;
    b->ctx=p;b->scl=scl;b->sda=sda;b->read_scl=read_scl;b->read_sda=read_sda;
    b->delay_us=delay_pins;b->now_us=now_pins;b->half_period_us=5;b->stretch_timeout_us=1000;
    scl(p,1);sda(p,1);return 0;
}
static uint32_t wave_now(void *ctx){f407_wave_adapter *a=ctx;return __HAL_TIM_GET_COUNTER(a->timer_1mhz);}
static int wave_write(void *ctx,uint8_t ch,uint8_t addr,uint8_t cmd){
    f407_wave_adapter *a=ctx;if(ch>=a->count)return -1;return swi_write_cmd(&a->buses[ch],addr,cmd);
}
static int wave_read(void *ctx,uint8_t ch,uint8_t addr,uint8_t cmd,uint8_t *p,uint8_t n){
    f407_wave_adapter *a=ctx;if(ch>=a->count)return -1;return swi_read_cmd(&a->buses[ch],addr,cmd,p,n);
}
int f407_bind_wave(wave_io *out,f407_wave_adapter *a){
    if(!out||!a||!a->timer_1mhz||!a->buses||!a->count||a->count>WAVE_MAX_SENSORS)return -1;
    out->ctx=a;out->now_us=wave_now;out->write_cmd=wave_write;out->read_cmd=wave_read;return 0;
}
