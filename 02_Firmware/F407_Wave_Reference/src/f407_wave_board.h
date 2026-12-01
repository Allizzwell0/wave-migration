#ifndef F407_WAVE_BOARD_H
#define F407_WAVE_BOARD_H
#include "f407_hal_adapter.h"
#define WAVE_SOCKET_COUNT 6u
/* Sensor ID and connector are independent. The full-board profile uses ID = socket. */
typedef struct { uint8_t sensor_id, socket; } wave_route;
typedef struct {
    wave_acq wave;
    f407_wave_adapter io_adapter;
    f407_bus_pins pins[WAVE_MAX_SENSORS];
    swi_bus buses[WAVE_MAX_SENSORS];
    wave_route route[WAVE_MAX_SENSORS];
} f407_board;
/* Storage b and timer must outlive acquisition. TIM2: already ticking at 1 MHz/32-bit. */
int f407_board_start(f407_board *b, TIM_HandleTypeDef *timer, const wave_route *route, uint8_t count);
#endif
