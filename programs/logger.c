/* With sensor.c: takes what the sensor sends, until the sensor says it is done. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("logger");

typedef struct
{
    uint32_t time_ms;
    int32_t value;
} reading;

int main(void)
{
    int32_t readings = wr_queue_open("readings", sizeof(reading), 4);
    int32_t done = wr_event_open("done");
    int32_t print = wr_mutex_open("print");
    reading r;
    for (;;)
    {
        int32_t things[2] = {readings, done};
        if (wr_wait_any(things, 2, WR_WAIT_FOREVER) == 1 && wr_queue_receive(readings, &r, 0) == -WR_EEMPTY)
            break;
        if (wr_queue_receive(readings, &r, 0) == 0)
        {
            wr_mutex_lock(print, WR_WAIT_FOREVER);
            printf("reading %d, taken at %u ms\n", (int)r.value, (unsigned)r.time_ms);
            wr_mutex_unlock(print);
        }
    }
    printf("the sensor is done\n");
    return 0;
}
