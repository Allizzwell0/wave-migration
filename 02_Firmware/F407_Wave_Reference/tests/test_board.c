#include "f407_wave_board.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
GPIO_TypeDef fakeb,fakec,faked,fakee;
void HAL_GPIO_WritePin(GPIO_TypeDef *p,uint16_t pin,GPIO_PinState s){assert(p->clocked);if(s){p->prepared|=pin;p->value|=pin;}else p->value&=~pin;}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p,uint16_t pin){return (p->value&pin)?GPIO_PIN_SET:GPIO_PIN_RESET;}
void HAL_GPIO_Init(GPIO_TypeDef *p,GPIO_InitTypeDef *x){assert(p->clocked&&(p->prepared&x->Pin));assert(x->Mode==GPIO_MODE_OUTPUT_OD&&x->Pull==GPIO_NOPULL);p->configured|=x->Pin;}
static void clr(void){fakeb=(GPIO_TypeDef){0};fakec=faked=fakee=fakeb;}
int main(void){
    f407_board b;TIM_HandleTypeDef t={0};wave_route single[]={{1,1}},five[]={{1,1},{2,2},{3,3},{4,4},{5,5}};
    assert(f407_board_start(&b,&t,single,1)==0);
    assert(fakeb.configured==0xc000&&!fakec.configured&&!faked.configured&&!fakee.configured);
    assert(b.pins[0].scl_pin==GPIO_PIN_14&&b.pins[0].sda_pin==GPIO_PIN_15);
    clr();wave_route dup[]={{1,1},{2,1}},badid[]={{1,1},{1,2}},badport[]={{1,7}};
    assert(f407_board_start(&b,&t,dup,2)<0&&f407_board_start(&b,&t,badid,2)<0&&f407_board_start(&b,&t,badport,1)<0);
    assert(f407_board_start(&b,&t,five,7)<0&&!fakeb.clocked&&!faked.clocked);
    assert(f407_board_start(&b,&t,five,5)==0);
    assert(faked.configured==((1u<<3)|(1u<<4))&&!(faked.configured&0x3000));
    assert(b.pins[2].scl_port==GPIOE&&b.pins[2].scl_pin==GPIO_PIN_11&&b.pins[2].sda_pin==GPIO_PIN_10);
    clr();five[2].socket=6;assert(f407_board_start(&b,&t,five,5)==0);
    assert(b.route[2].sensor_id==3&&b.route[2].socket==6&&b.pins[2].scl_port==GPIOD&&b.pins[2].scl_pin==GPIO_PIN_12&&b.pins[2].sda_pin==GPIO_PIN_13);
    assert(!(fakee.configured&(GPIO_PIN_10|GPIO_PIN_11)));puts("GPIO: IIC1 alone, five sockets, S3 reroute to IIC6, invalid routes rejected prior to GPIO, open-drain pre-release PASS");
    clr();
    wave_route all[]={{1,1},{2,2},{3,3},{4,4},{5,5},{6,6}};
    assert(f407_board_start(&b,&t,all,6)==0);
    assert(b.wave.count==6 && b.route[5].sensor_id==6 && b.route[5].socket==6);
    assert((faked.configured & 0x3000)==0x3000);
}
