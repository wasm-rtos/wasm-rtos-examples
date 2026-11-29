/* A bezel and buttons, as on a watch: turns add up, a press of Select ends it. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("input");

int main(void)
{
    int32_t bezel = wr_input_open_cstr("bezel");
    int32_t buttons = wr_input_open_cstr("buttons");
    int32_t both[2] = {bezel, buttons};
    wr_input_event events[8];
    int position = 0;
    if (bezel < 0 || buttons < 0)
        return 1;
    for (;;)
    {
        int32_t which = wr_wait_any(both, 2, WR_WAIT_FOREVER);
        int32_t n = wr_input_read(both[which], events, 8);
        for (int32_t i = 0; i < n; ++i)
        {
            if (events[i].type == WR_EVENT_ROTATE)
                printf("bezel at %d\n", position += events[i].value);
            else if (events[i].type == WR_EVENT_KEY && events[i].code == WR_KEY_SELECT && events[i].value == WR_KEY_PRESSED)
                return printf("select pressed at %d\n", position), 0;
        }
    }
}
