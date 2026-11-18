#ifndef SOFT_I2C_H
#define SOFT_I2C_H
#include <stddef.h>
#include <stdint.h>
/* GPIO must be open-drain: release never drives a line high. */
typedef struct {
    void *ctx;
    void (*scl)(void *ctx, int release);
    void (*sda)(void *ctx, int release);
    int (*read_scl)(void *ctx);
    int (*read_sda)(void *ctx);
    void (*delay_us)(void *ctx, uint32_t us);
    uint32_t (*now_us)(void *ctx);
    uint32_t half_period_us, stretch_timeout_us;
} swi_bus;
typedef enum { SWI_OK=0, SWI_NACK=-1, SWI_TIMEOUT=-2, SWI_BUSY=-3, SWI_PARAM=-4 } swi_status;
/* 7-bit address, not the 0xEC/0xED address bytes. */
swi_status swi_write_cmd(swi_bus *b,uint8_t addr7,uint8_t cmd);
swi_status swi_read_cmd(swi_bus *b,uint8_t addr7,uint8_t cmd,uint8_t *dst,size_t n);
#endif
