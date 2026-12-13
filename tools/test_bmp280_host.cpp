// c++ -o /tmp/t tools/test_bmp280_host.cpp && /tmp/t
#include <assert.h>
#include <stdio.h>
#include "../src/mesh/Bmp280.h"

int main() {
    // Worked example from the Bosch BMP280 datasheet (section 3.12)
    Bmp280Calib c = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
    int32_t tFine;
    assert(bmp280Temp(c, 519888, tFine) == 2508);
    uint32_t p = bmp280Pressure(c, 415148, tFine);
    printf("P=%u Pa\n", (unsigned)p);
    assert(p >= 100645 && p <= 100660);  // datasheet: 100653
    puts("OK");
}
