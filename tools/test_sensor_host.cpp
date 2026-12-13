// c++ -o /tmp/t tools/test_sensor_host.cpp && /tmp/t
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/mesh/SensorPayload.h"
#include "../src/mesh/Bmp280.h"

// Reference: floating point humidity formula from the BME280 datasheet, appendix 8.1
static double humRef(const Bme280HumCalib& c, int32_t adc, int32_t tFine) {
    double v = tFine - 76800.0;
    v = (adc - (c.h4 * 64.0 + c.h5 / 16384.0 * v)) * (c.h2 / 65536.0 *
        (1.0 + c.h6 / 67108864.0 * v * (1.0 + c.h3 / 67108864.0 * v)));
    v *= 1.0 - c.h1 * v / 524288.0;
    return v > 100 ? 100 : (v < 0 ? 0 : v);
}

int main() {
    Bme280HumCalib c = {75, 0, 362, 313, 50, 30};  // values of a real BME280
    for (int32_t adc = 20000; adc <= 45000; adc += 500)
        for (int32_t tFine = -50000; tFine <= 250000; tFine += 50000)
            assert(fabs(bme280Humidity(c, adc, tFine) / 1024.0 - humRef(c, adc, tFine)) < 0.5);

    uint32_t v = sensorPack(true, 218, 47, 98992, 4282, false);
    assert((v & 0x7FF) == 618 && ((v >> 11) & 0x7F) == 47 && ((v >> 18) & 0x1FFF) == 6899 && (v >> 31) == 0);
    v = sensorPack(true, -125, -1, 101325, 4282, true);
    assert((v & 0x7FF) == 275 && ((v >> 11) & 0x7F) == 127 && ((v >> 18) & 0x1FFF) == 428 && (v >> 31) == 1);
    v = sensorPack(false, 0, -1, 0, 3700, false);
    assert((v & 0x7FF) == 2047 && ((v >> 18) & 0x1FFF) == 8191);
    puts("OK");
}
