#ifndef F407_HAL_ADAPTER_H
#define F407_HAL_ADAPTER_H
#include "stm32f4xx_hal.h"
#include "soft_i2c.h"
#include "wave_acq.h"
/* Populated for this board by f407_wave_board.c from board_iic.def. */
typedef struct {
    GPIO_TypeDef *scl_port,*sda_port;
    uint16_t scl_pin,sda_pin;
    TIM_HandleTypeDef *timer_1mhz;
} f407_bus_pins;
typedef struct {TIM_HandleTypeDef *timer_1mhz;swi_bus *buses;uint8_t count;} f407_wave_adapter;
/* Preconditions: clocks enabled, GPIO configured output open-drain, suitable
 * external pull-ups checked, timer running at exactly 1 MHz and 32-bit. */
int f407_bind_swi(swi_bus *bus,f407_bus_pins *pins);
int f407_bind_wave(wave_io *out,f407_wave_adapter *adapter);
#endif
