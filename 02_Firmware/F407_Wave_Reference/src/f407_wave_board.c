#include "f407_wave_board.h"
#include <string.h>
typedef struct {GPIO_TypeDef *scl; uint16_t cs; GPIO_TypeDef *sda; uint16_t ds;} socket_pins;
#define WAVE_SOCKET(id,cp,ci,dp,di) [id-1]={GPIO##cp,GPIO_PIN_##ci,GPIO##dp,GPIO_PIN_##di},
static const socket_pins sockets[WAVE_SOCKET_COUNT]={
#include "board_iic.def"
};
#undef WAVE_SOCKET
static void gpio_clock(GPIO_TypeDef *port){
    if(port==GPIOB){ __HAL_RCC_GPIOB_CLK_ENABLE(); }
    else if(port==GPIOC){ __HAL_RCC_GPIOC_CLK_ENABLE(); }
    else if(port==GPIOD){ __HAL_RCC_GPIOD_CLK_ENABLE(); }
    else if(port==GPIOE){ __HAL_RCC_GPIOE_CLK_ENABLE(); }
}
static void release_and_init(GPIO_TypeDef *port,uint16_t pin){
    GPIO_InitTypeDef init={0};
    gpio_clock(port);
    /* Preload ODR high before selecting open drain; high means release, not drive. */
    HAL_GPIO_WritePin(port,pin,GPIO_PIN_SET);
    init.Pin=pin; init.Mode=GPIO_MODE_OUTPUT_OD; init.Pull=GPIO_NOPULL; init.Speed=GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port,&init);
}
int f407_board_start(f407_board *b,TIM_HandleTypeDef *timer,const wave_route *r,uint8_t n){
    uint32_t used_s=0,used_id=0;
    if(!b||!timer||!r||n==0||n>WAVE_MAX_SENSORS)return -1;
    for(uint8_t i=0;i<n;i++){
        if(!r[i].socket||r[i].socket>WAVE_SOCKET_COUNT||!r[i].sensor_id||r[i].sensor_id>WAVE_MAX_SENSORS)return -1;
        uint32_t s=1u<<r[i].socket, id=1u<<r[i].sensor_id;
        if((s&used_s)||(id&used_id))return -1;
        used_s|=s;used_id|=id;
    }
    /* Accept a route from this board's previous configuration, too. */
    wave_route copy[WAVE_MAX_SENSORS];memcpy(copy,r,n*sizeof(copy[0]));
    memset(b,0,sizeof *b);memcpy(b->route,copy,n*sizeof(copy[0]));
    for(uint8_t i=0;i<n;i++){
        const socket_pins *p=&sockets[copy[i].socket-1];
        release_and_init(p->scl,p->cs);release_and_init(p->sda,p->ds);
        b->pins[i]=(f407_bus_pins){.scl_port=p->scl,.sda_port=p->sda,.scl_pin=p->cs,.sda_pin=p->ds,.timer_1mhz=timer};
        if(f407_bind_swi(&b->buses[i],&b->pins[i])!=0)return -2;
    }
    b->io_adapter=(f407_wave_adapter){timer,b->buses,n};wave_io io;
    if(f407_bind_wave(&io,&b->io_adapter)!=0)return -3;
    return wave_init(&b->wave,io,n);
}
