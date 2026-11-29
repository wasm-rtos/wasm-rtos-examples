/* A periodic timer and a one-shot: expirations are counted, so none is lost. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("timers");

int main(void)
{
    int32_t every5 = wr_timer_create(5, WR_TIMER_PERIODIC);
    int32_t once = wr_timer_create(32, 0);
    int32_t both[2] = {every5, once};
    int count = 0;
    wr_timer_start(every5);
    wr_timer_start(once);
    for (;;)
    {
        int32_t which = wr_wait_any(both, 2, WR_WAIT_FOREVER);
        if (which == 0)
            count += wr_timer_read(every5);
        else
            break;
    }
    wr_timer_read(once);
    printf("the one-shot fired after %d periods of 5 ms\n", count);
    wr_timer_stop(every5);
    return 0;
}
