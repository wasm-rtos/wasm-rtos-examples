/* Draws on display "main" by rectangles: a frame, a filled box and an 8 x 8 picture. */
#include "wasm-rtos.h"

WR_APP_NAME("display");

int main(void)
{
    static const uint8_t smile[8] = {0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x99, 0x42, 0x3C};
    int32_t screen = wr_display_open_cstr("main");
    uint32_t width, height;
    if (screen < 0)
        return 1;
    width = (uint32_t)wr_display_get(screen, WR_DISPLAY_WIDTH);
    height = (uint32_t)wr_display_get(screen, WR_DISPLAY_HEIGHT);
    wr_display_fill(screen, 0, 0, width, height, WR_PIXEL_MONO1, 0);
    wr_display_fill(screen, 0, 0, width, 1, WR_PIXEL_MONO1, 1);
    wr_display_fill(screen, 0, height - 1, width, 1, WR_PIXEL_MONO1, 1);
    wr_display_fill(screen, 0, 0, 1, height, WR_PIXEL_MONO1, 1);
    wr_display_fill(screen, width - 1, 0, 1, height, WR_PIXEL_MONO1, 1);
    wr_display_fill(screen, 16, 16, 32, 32, WR_PIXEL_MONO1, 1);
    wr_display_write(screen, 80, 24, 8, 8, WR_PIXEL_MONO1, smile, sizeof smile);
    wr_display_flush(screen);
    return 0;
}
