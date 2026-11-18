#ifndef WAVE_MS5837_30BA_MATH_H
#define WAVE_MS5837_30BA_MATH_H
#include <stdbool.h>
#include <stdint.h>

/* Math only: no GPIO, I2C, scheduler, persistent state or 02BA support. */
typedef struct {
    int32_t temperature_milli_c; /* 19814 == 19.814 C */
    int32_t pressure_pa;         /* 399980 == 3999.8 mbar */
} ms5837_30ba_result;

/* prom[0..6] are seven 16-bit words read high-byte first, prom[7] ignored. */
uint8_t ms5837_crc4(const uint16_t prom[8]);
bool ms5837_prom_crc_ok(const uint16_t prom[8]);
/* Optional first-order output for published test vector; second_order=true in use.
 * Each device requires its own calibration words C1..C6. */
bool ms5837_30ba_compensate(const uint16_t c[6], uint32_t d1, uint32_t d2,
                             bool second_order, ms5837_30ba_result *out);
#endif
