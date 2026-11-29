/* A GC9A01 panel on "spi0": commands with DC low, their bytes with DC high. */
#include "wasm-rtos.h"
#include "wasm-rtos-devices.h"

WR_APP_NAME("spi");

static void command(int32_t lcd, int32_t dc, uint8_t code, const uint8_t* data, uint32_t length)
{
    wr_gpio_set(dc, 0);
    wr_spi_write(lcd, &code, 1);
    if (length)
    {
        wr_gpio_set(dc, 1);
        wr_spi_write(lcd, data, length);
    }
}

int main(void)
{
    static const uint8_t window[4] = {0, 0, 0, 9}; /* columns 0..9, then rows 0..9 */
    static uint8_t red[10 * 10 * 2];
    int32_t lcd = wr_spi_open_cstr("spi0", "lcd-cs", WR_SPI_MODE_0, 40000000);
    int32_t dc = wr_gpio_open_cstr("lcd-dc", WR_GPIO_OUTPUT);
    if (lcd < 0 || dc < 0)
        return 1;
    for (uint32_t i = 0; i < sizeof red; i += 2)
        red[i] = 0xF8; /* RGB565 red, high byte first */
    command(lcd, dc, 0x11, 0, 0); /* sleep out */
    command(lcd, dc, 0x29, 0, 0); /* display on */
    command(lcd, dc, 0x2A, window, 4);
    command(lcd, dc, 0x2B, window, 4);
    command(lcd, dc, 0x2C, red, sizeof red); /* a red square of 10 x 10 */
    return 0;
}
