/* An LM75 temperature sensor at 0x48 on "i2c0": a register read. */
#include <stdio.h>

#include "wasm-rtos.h"
#include "wasm-rtos-devices.h"

WR_APP_NAME("i2c");

int main(void)
{
    int32_t sensor = wr_i2c_open_cstr("i2c0", 0x48);
    uint8_t reg = 0x00, value[2];
    int32_t tenths;
    if (sensor < 0 || wr_i2c_write_read(sensor, &reg, 1, value, 2) < 0)
        return 1;
    tenths = (int8_t)value[0] * 10 + ((value[1] & 0x80) ? 5 : 0); /* whole degrees, then a half in the top bit */
    printf("%d.%d C\n", (int)(tenths / 10), (int)(tenths % 10));
    return 0;
}
