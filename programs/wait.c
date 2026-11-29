/* Waiting for several things at once: a button and a timer. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("wait");

int main(void)
{
    int32_t button = wr_gpio_open_cstr("button-a", WR_GPIO_PULL_UP);
    int32_t tick = wr_timer_create(10, WR_TIMER_PERIODIC);
    int32_t things[2] = {button, tick};
    int presses = 0, ticks = 0;
    if (button < 0 || tick < 0)
        return 1;
    wr_gpio_watch(button, WR_GPIO_FALLING);
    wr_timer_start(tick);
    while (presses < 2)
    {
        int32_t which = wr_wait_any(things, 2, WR_WAIT_FOREVER);
        if (which == 0)
            printf("button pressed (%d)\n", presses += wr_gpio_events(button));
        else if (which == 1)
            ticks += wr_timer_read(tick);
    }
    printf("%d ticks of 10 ms meanwhile\n", ticks);
    return 0;
}
