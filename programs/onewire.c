/* DS18B20 sensors on 1-Wire bus "ow0": found by a search, each read in thousandths of a degree. */
#include <stdio.h>

#include "wasm-rtos.h"
#include "wasm-rtos-devices.h"

WR_APP_NAME("onewire");

int main(void)
{
    wr_onewire_search_state search = {0};
    while (wr_onewire_search_cstr("ow0", &search, 0) == 1)
    {
        int32_t millicelsius = 0, sensor;
        if ((search.rom & 0xFF) != WR_DS18B20_FAMILY)
            continue;
        sensor = wr_onewire_open_cstr("ow0", search.rom);
        if (wr_ds18b20_convert(sensor) == 0 && wr_ds18b20_read(sensor, &millicelsius) == 0)
            printf("sensor %08x%08x: %d.%03d C\n", (unsigned)(search.rom >> 32), (unsigned)search.rom,
                   (int)(millicelsius / 1000), (int)(millicelsius % 1000));
        wr_close(sensor);
    }
    return 0;
}
