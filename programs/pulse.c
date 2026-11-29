/* Eight addressable LEDs (WS2812): a rainbow of colors. */
#include <stdio.h>

#include "wasm-rtos.h"
#include "wasm-rtos-devices.h"

WR_APP_NAME("pulse");

int main(void)
{
    static const uint8_t rgb[8][3] = {{64, 0, 0}, {64, 32, 0}, {64, 64, 0}, {0, 64, 0},
                                      {0, 64, 64}, {0, 0, 64}, {32, 0, 64}, {64, 64, 64}};
    uint8_t grb[8 * 3];
    int32_t strip = wr_pulse_open_cstr("leds", 0), result;
    if (strip < 0)
        return printf("no LEDs: %d\n", (int)strip), 1;
    for (int i = 0; i < 8; ++i)
        grb[3 * i] = rgb[i][1], grb[3 * i + 1] = rgb[i][0], grb[3 * i + 2] = rgb[i][2]; /* sent green, red, blue */
    if ((result = wr_ws2812_show(strip, grb, sizeof grb)) < 0)
        return printf("not shown: %d\n", (int)result), 1;
    return 0;
}
