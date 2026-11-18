#include "ms5837_30ba_math.h"
#include <limits.h>
#include <stddef.h>
#include <float.h>
#include <math.h>

_Static_assert(DBL_MANT_DIG >= 53, "This implementation requires 64-bit double precision");

uint8_t ms5837_crc4(const uint16_t prom[8]) {
    if (!prom) return 0;
    uint16_t words[8], remainder = 0;
    for (int i = 0; i < 7; ++i) words[i] = prom[i];
    words[0] &= 0x0fffu;
    words[7] = 0;
    for (int i = 0; i < 16; ++i) {
        remainder ^= (i & 1) ? (words[i / 2] & 0xffu) : (words[i / 2] >> 8);
        for (int bit = 0; bit < 8; ++bit) {
            remainder = (uint16_t)((remainder & 0x8000u)
                ? ((uint32_t)remainder << 1) ^ 0x3000u
                : ((uint32_t)remainder << 1));
        }
    }
    return (uint8_t)((remainder >> 12) & 0x0fu);
}
bool ms5837_prom_crc_ok(const uint16_t prom[8]) {
    if (!prom) return false;
    bool any = false, all_ff = true;
    for (int i = 0; i < 7; ++i) {
        any |= prom[i] != 0;
        all_ff &= prom[i] == 0xffffu;
    }
    return any && !all_ff && ms5837_crc4(prom) == ((prom[0] >> 12) & 0x0fu);
}
bool ms5837_30ba_compensate(const uint16_t c[6], uint32_t d1, uint32_t d2,
                            bool second_order, ms5837_30ba_result *out) {
    if (!c || !out || d1 == 0 || d2 == 0 || d1 >= 0x00ffffffu || d2 >= 0x00ffffffu)
        return false;
    const double dt = (double)d2 - (double)c[4] * 256.0;
    double temp = 2000.0 + dt * (double)c[5] / 8388608.0;
    double off = (double)c[1] * 65536.0 + (double)c[3] * dt / 128.0;
    double sens = (double)c[0] * 32768.0 + (double)c[2] * dt / 256.0;
    if (second_order) {
        double ti, offi, sensi;
        const double delta = temp - 2000.0;
        const double delta2 = delta * delta;
        if (temp < 2000.0) {
            ti = 3.0 * dt * dt / 8589934592.0;
            offi = 3.0 * delta2 / 2.0;
            sensi = 5.0 * delta2 / 8.0;
            if (temp < -1500.0) {
                const double very_cold = temp + 1500.0;
                offi += 7.0 * very_cold * very_cold;
                sensi += 4.0 * very_cold * very_cold;
            }
        } else {
            ti = 2.0 * dt * dt / 137438953472.0;
            offi = delta2 / 16.0;
            sensi = 0.0;
        }
        temp -= ti;
        off -= offi;
        sens -= sensi;
    }
    /* Equation gives 0.1 mbar units. 0.1 mbar = 10 Pa. */
    const double pressure_pa = (((double)d1 * sens / 2097152.0) - off) / 8192.0 * 10.0;
    const double temp_mc = temp * 10.0; /* 0.01 C -> 0.001 C */
    if (!isfinite(temp_mc) || !isfinite(pressure_pa) || temp_mc < INT32_MIN || temp_mc > INT32_MAX || pressure_pa < INT32_MIN || pressure_pa > INT32_MAX)
        return false;
    out->temperature_milli_c = (int32_t)llround(temp_mc);
    out->pressure_pa = (int32_t)llround(pressure_pa);
    return true;
}
