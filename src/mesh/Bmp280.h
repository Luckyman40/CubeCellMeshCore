#pragma once
#include <stdint.h>

// Minimal BMP280/BME280 driver (temperature, pressure, BME280 humidity), integer only to save Flash.
// Compensation formulas: Bosch BMP280 datasheet, section 8.2.

struct Bmp280Calib {
    uint16_t t1; int16_t t2, t3;
    uint16_t p1; int16_t p2, p3, p4, p5, p6, p7, p8, p9;
};
// Registers 0x88..0x9F are little-endian, same as the Cortex-M0+: read straight into the struct.
static_assert(sizeof(Bmp280Calib) == 24, "calib layout");

// Returns temperature in 0.01 degC, sets tFine for the pressure formula.
static inline int32_t bmp280Temp(const Bmp280Calib& c, int32_t adcT, int32_t& tFine) {
    int32_t v1 = (((adcT >> 3) - ((int32_t)c.t1 << 1)) * c.t2) >> 11;
    int32_t v2 = (((((adcT >> 4) - (int32_t)c.t1) * ((adcT >> 4) - (int32_t)c.t1)) >> 12) * c.t3) >> 14;
    tFine = v1 + v2;
    return (tFine * 5 + 128) >> 8;
}

// Returns pressure in Pa (0 on invalid calibration). 32-bit variant.
static inline uint32_t bmp280Pressure(const Bmp280Calib& c, int32_t adcP, int32_t tFine) {
    int32_t v1 = (tFine >> 1) - 64000;
    int32_t v2 = (((v1 >> 2) * (v1 >> 2)) >> 11) * c.p6;
    v2 += (v1 * c.p5) << 1;
    v2 = (v2 >> 2) + ((int32_t)c.p4 << 16);
    v1 = (((c.p3 * (((v1 >> 2) * (v1 >> 2)) >> 13)) >> 3) + ((c.p2 * v1) >> 1)) >> 18;
    v1 = ((32768 + v1) * (int32_t)c.p1) >> 15;
    if (v1 == 0) return 0;
    uint32_t p = ((uint32_t)(1048576 - adcP) - (v2 >> 12)) * 3125;
    p = (p < 0x80000000UL) ? (p << 1) / (uint32_t)v1 : (p / (uint32_t)v1) * 2;
    v1 = (c.p9 * (int32_t)(((p >> 3) * (p >> 3)) >> 13)) >> 12;
    v2 = ((int32_t)(p >> 2) * c.p8) >> 13;
    return (uint32_t)((int32_t)p + ((v1 + v2 + c.p7) >> 4));
}

struct Bme280HumCalib { uint8_t h1, h3; int16_t h2, h4, h5; int8_t h6; };

// Returns relative humidity in %RH * 1024 (Bosch BME280 datasheet, section 4.2.3).
static inline uint32_t bme280Humidity(const Bme280HumCalib& c, int32_t adcH, int32_t tFine) {
    int32_t v = tFine - 76800;
    v = ((((adcH << 14) - ((int32_t)c.h4 << 20) - ((int32_t)c.h5 * v)) + 16384) >> 15) *
        (((((((v * c.h6) >> 10) * (((v * c.h3) >> 11) + 32768)) >> 10) + 2097152) * c.h2 + 8192) >> 14);
    v -= ((((v >> 15) * (v >> 15)) >> 7) * c.h1) >> 4;
    v = v < 0 ? 0 : (v > 419430400 ? 419430400 : v);
    return (uint32_t)(v >> 12);
}

#ifdef CUBECELL
#include <Wire.h>

static inline bool bmp280ReadRegs(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(addr, len) != len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
}

static inline bool bmp280Write(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

// humidity is -1 on a BMP280, which has no humidity sensor
static inline bool bmp280ReadAt(uint8_t addr, int16_t& deciC, uint32_t& pa, int8_t& humidity) {
    uint8_t id, d[8];
    Bmp280Calib c;
    if (!bmp280ReadRegs(addr, 0xD0, &id, 1) || (id != 0x58 && id != 0x60)) return false;
    if (!bmp280ReadRegs(addr, 0x88, (uint8_t*)&c, sizeof(c))) return false;
    bool hasHum = (id == 0x60);
    if (hasHum && !bmp280Write(addr, 0xF2, 0x01)) return false;  // humidity x1, latched by ctrl_meas
    if (!bmp280Write(addr, 0xF4, 0x25)) return false;  // x1 oversampling, forced mode: sensor sleeps again
    delay(12);
    if (!bmp280ReadRegs(addr, 0xF7, d, hasHum ? 8 : 6)) return false;
    int32_t adcP = ((int32_t)d[0] << 12) | ((int32_t)d[1] << 4) | (d[2] >> 4);
    int32_t adcT = ((int32_t)d[3] << 12) | ((int32_t)d[4] << 4) | (d[5] >> 4);
    int32_t tFine;
    int32_t t = bmp280Temp(c, adcT, tFine);
    deciC = (int16_t)((t + (t < 0 ? -5 : 5)) / 10);
    pa = bmp280Pressure(c, adcP, tFine);
    humidity = -1;
    if (hasHum) {
        uint8_t h1, e[7];
        if (bmp280ReadRegs(addr, 0xA1, &h1, 1) && bmp280ReadRegs(addr, 0xE1, e, sizeof(e))) {
            Bme280HumCalib hc = {h1, e[2], (int16_t)(e[0] | (e[1] << 8)),
                                 (int16_t)(((int8_t)e[3] * 16) | (e[4] & 0x0F)),
                                 (int16_t)(((int8_t)e[5] * 16) | (e[4] >> 4)), (int8_t)e[6]};
            humidity = (int8_t)((bme280Humidity(hc, ((int32_t)d[6] << 8) | d[7], tFine) + 512) >> 10);
        }
    }
    return pa != 0;
}

// Probes both I2C addresses; false if no sensor answers.
static inline bool bmp280Read(int16_t& deciC, uint32_t& pa, int8_t& humidity) {
    Wire.begin();
    bool ok = bmp280ReadAt(0x76, deciC, pa, humidity) || bmp280ReadAt(0x77, deciC, pa, humidity);
    Wire.end();
    return ok;
}
#endif
