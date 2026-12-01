#ifndef WAVE_BENCH_H
#define WAVE_BENCH_H
#include "stm32f4xx_hal.h"
#include "wave_wire.h"
#ifndef WAVE_ACTIVE
#define WAVE_ACTIVE 1
#endif
#ifndef WAVE_LINK
#define WAVE_LINK 0 /* 0=SWD only, 1=USART1 TX, 2=CAN1 */
#endif
#ifndef WAVE_NODE
#define WAVE_NODE 1
#endif
#ifndef WAVE_PERIOD_US
#define WAVE_PERIOD_US 100000u
#endif
#if (WAVE_ACTIVE != 1 && WAVE_ACTIVE != 5 && WAVE_ACTIVE != 6) || WAVE_LINK < 0 || WAVE_LINK > 2 || WAVE_NODE < 1 || WAVE_NODE > 127 || WAVE_PERIOD_US < 50000 || WAVE_PERIOD_US > 1000000
#error Invalid bench profile
#endif
int bench_clock_and_timer(TIM_HandleTypeDef *tim);
int bench_link_init(void);
int bench_link_offer(const uint8_t *frame,size_t len);
void bench_link_poll(uint32_t us);
extern volatile uint32_t bench_link_faults;
#endif
