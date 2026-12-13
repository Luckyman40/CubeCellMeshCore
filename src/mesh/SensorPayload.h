#pragma once
#include <stdint.h>

// Sensor readings carried in clear in the ADVERT feat1 (low 16 bits) and feat2 (high 16 bits).
//   bits 0..10   temperature: 0.1 degC + 400 (2047 = none)
//   bits 11..17  humidity: %RH (127 = none)
//   bits 18..30  pressure: 0.1 hPa - 3000, or battery: 0.01 V when bit 31 is set (8191 = none)
//   bit 31       1 = the slot holds the battery voltage
static inline uint32_t sensorClamp(int32_t v, int32_t hi) {
    return v < 0 ? 0 : (v > hi ? hi : v);
}

static inline uint32_t sensorPack(bool hasSensor, int16_t deciC, int8_t humidity,
                                  uint32_t pa, uint16_t batteryMv, bool sendBattery) {
    uint32_t t = 2047, h = 127, slot = 8191;
    if (hasSensor) {
        t = sensorClamp((int32_t)deciC + 400, 2046);
        if (humidity >= 0) h = sensorClamp(humidity, 100);
    }
    if (sendBattery) slot = sensorClamp(batteryMv / 10, 8190);
    else if (hasSensor) slot = sensorClamp((int32_t)(pa / 10) - 3000, 8190);
    return t | (h << 11) | (slot << 18) | ((uint32_t)sendBattery << 31);
}
