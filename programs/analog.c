/* An analog input in millivolts, and an analog output set to a voltage. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("analog");

int main(void)
{
    int32_t battery = wr_adc_open_cstr("battery");
    int32_t out = wr_dac_open_cstr("dac0");
    if (battery < 0 || out < 0)
        return 1;
    printf("battery %d mV, raw %d of %d\n", (int)wr_adc_read_mv(battery), (int)wr_adc_read(battery),
           (int)wr_adc_get(battery, WR_ADC_MAX));
    wr_dac_write_mv(out, 1650);
    return 0;
}
