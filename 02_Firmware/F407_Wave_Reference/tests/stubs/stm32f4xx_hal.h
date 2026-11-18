/* Host-only test doubles for the GPIO binding; never include these in a target build. */
#ifndef STUB_STM32F4XX_HAL_H
#define STUB_STM32F4XX_HAL_H
#include <stdint.h>
typedef struct {uint32_t value, prepared, configured, clocked;} GPIO_TypeDef;
typedef struct {uint32_t counter;} TIM_HandleTypeDef;
typedef enum {GPIO_PIN_RESET=0,GPIO_PIN_SET=1} GPIO_PinState;
typedef struct {uint32_t Pin,Mode,Pull,Speed,Alternate;} GPIO_InitTypeDef;
extern GPIO_TypeDef fakeb,fakec,faked,fakee;
#define GPIOB (&fakeb)
#define GPIOC (&fakec)
#define GPIOD (&faked)
#define GPIOE (&fakee)
#define __HAL_RCC_GPIOB_CLK_ENABLE() (fakeb.clocked=1)
#define __HAL_RCC_GPIOC_CLK_ENABLE() (fakec.clocked=1)
#define __HAL_RCC_GPIOD_CLK_ENABLE() (faked.clocked=1)
#define __HAL_RCC_GPIOE_CLK_ENABLE() (fakee.clocked=1)
#define GPIO_MODE_OUTPUT_OD 17u
#define GPIO_NOPULL 0u
#define GPIO_SPEED_FREQ_LOW 0u
#define GPIO_PIN_0 (1u<<0)
#define GPIO_PIN_1 (1u<<1)
#define GPIO_PIN_2 (1u<<2)
#define GPIO_PIN_3 (1u<<3)
#define GPIO_PIN_4 (1u<<4)
#define GPIO_PIN_5 (1u<<5)
#define GPIO_PIN_6 (1u<<6)
#define GPIO_PIN_7 (1u<<7)
#define GPIO_PIN_8 (1u<<8)
#define GPIO_PIN_9 (1u<<9)
#define GPIO_PIN_10 (1u<<10)
#define GPIO_PIN_11 (1u<<11)
#define GPIO_PIN_12 (1u<<12)
#define GPIO_PIN_13 (1u<<13)
#define GPIO_PIN_14 (1u<<14)
#define GPIO_PIN_15 (1u<<15)
void HAL_GPIO_WritePin(GPIO_TypeDef *,uint16_t,GPIO_PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *,uint16_t);
void HAL_GPIO_Init(GPIO_TypeDef *,GPIO_InitTypeDef *);
#define __HAL_TIM_GET_COUNTER(t) ((t)->counter)
#endif
