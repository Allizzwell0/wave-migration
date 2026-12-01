#ifndef WAVE_ACQ_H
#define WAVE_ACQ_H
#include <stdbool.h>
#include <stdint.h>
#include "ms5837_30ba_math.h"
#define WAVE_MAX_SENSORS 6
#define WAVE_D1_VALID 0x01u
#define WAVE_D2_VALID 0x02u
#define WAVE_IO_ERROR 0x08u
#define WAVE_PROM_ERROR 0x10u
#define WAVE_UNSYNCED 0x20u

/* All functions invoked in a single non-interrupt thread; not reentrant. */
typedef struct {
    void *ctx;
    uint32_t (*now_us)(void *ctx);
    int (*write_cmd)(void *ctx,uint8_t channel,uint8_t addr7,uint8_t cmd);
    int (*read_cmd)(void *ctx,uint8_t channel,uint8_t addr7,uint8_t cmd,uint8_t *data,uint8_t len);
} wave_io;
typedef enum { CH_RESET,CH_WAIT_RESET,CH_READ_PROM,CH_READY,CH_FAULT,
               CH_START_D1,CH_WAIT_D1,CH_START_D2,CH_WAIT_D2,CH_DONE } wave_state;
typedef struct {
    wave_state state;
    uint16_t prom[8];uint8_t prom_index,status;
    uint32_t deadline_us,d1,d2,t_d1_done_us,t_d2_done_us;
    ms5837_30ba_result value;
} wave_channel;
typedef struct {
    wave_io io;uint8_t count;bool active;
    uint32_t reset_wait_us,conversion_wait_us,round_start_us,sequence;
    wave_channel channel[WAVE_MAX_SENSORS];
} wave_acq;
/* Times are local 32-bit 1 MHz microseconds. Deadline comparisons are valid
 * when delays and polling gaps are less than 2^31 microseconds. */
int wave_init(wave_acq *w,wave_io io,uint8_t count);
void wave_poll(wave_acq *w);
bool wave_init_done(const wave_acq *w);
int wave_start_round(wave_acq *w);
bool wave_round_done(const wave_acq *w);
/* After consuming a completed round, return READY channels to their idle state. */
int wave_consume_round(wave_acq *w);
/* Between rounds, restart failed ports from reset and reread their calibration. */
void wave_retry_faults(wave_acq *w);
#endif
