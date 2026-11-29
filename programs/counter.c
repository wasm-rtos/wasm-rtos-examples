/* An encoder counted by hardware: asleep until it has moved 10 steps, three times. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("counter");

int main(void)
{
    int32_t wheel = wr_counter_open_cstr("enc0", WR_COUNTER_X4, 1000);
    int32_t count = 0;
    if (wheel < 0)
        return 1;
    for (int i = 0; i < 3; ++i)
    {
        wr_counter_watch(wheel, INT32_MIN, count + 10); /* wake past 10 more steps */
        wr_wait_any(&wheel, 1, WR_WAIT_FOREVER);
        wr_counter_read(wheel, &count);
        printf("at %d steps\n", (int)count);
    }
    return 0;
}
