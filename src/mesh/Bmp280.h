#pragma once
#include <stdint.h>

// Minimal BMP280/BME280 driver (temperature + pressure), integer only to save Flash.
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

static inline bool bmp280ReadAt(uint8_t addr, int16_t& deciC, uint32_t& pa) {
    uint8_t id, d[6];
    Bmp280Calib c;
    if (!bmp280ReadRegs(addr, 0xD0, &id, 1) || (id != 0x58 && id != 0x60)) return false;
    if (!bmp280ReadRegs(addr, 0x88, (uint8_t*)&c, sizeof(c))) return false;
    Wire.beginTransmission(addr);
    Wire.write(0xF4);
    Wire.write(0x25);  // x1 oversampling, forced mode: sensor sleeps again afterwards
    if (Wire.endTransmission() != 0) return false;
    delay(10);
    if (!bmp280ReadRegs(addr, 0xF7, d, sizeof(d))) return false;
    int32_t adcP = ((int32_t)d[0] << 12) | ((int32_t)d[1] << 4) | (d[2] >> 4);
    int32_t adcT = ((int32_t)d[3] << 12) | ((int32_t)d[4] << 4) | (d[5] >> 4);
    int32_t tFine;
    int32_t t = bmp280Temp(c, adcT, tFine);
    deciC = (int16_t)((t + (t < 0 ? -5 : 5)) / 10);
    pa = bmp280Pressure(c, adcP, tFine);
    return pa != 0;
}

// Probes both I2C addresses; false if no sensor answers.
static inline bool bmp280Read(int16_t& deciC, uint32_t& pa) {
    Wire.begin();
    bool ok = bmp280ReadAt(0x76, deciC, pa) || bmp280ReadAt(0x77, deciC, pa);
    Wire.end();
    return ok;
}
#endif
