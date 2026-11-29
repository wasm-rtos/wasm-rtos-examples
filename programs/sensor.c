/* With logger.c: two programs share a named queue, and an event group says when it is done. */
#include "wasm-rtos.h"

WR_APP_NAME("sensor");

typedef struct
{
    uint32_t time_ms;
    int32_t value;
} reading;

int main(void)
{
    int32_t readings = wr_queue_open("readings", sizeof(reading), 4);
    int32_t done = wr_event_open("done");
    for (int32_t i = 1; i <= 5; ++i)
    {
        reading r = {(uint32_t)wr_time_ms(), i * i};
        wr_queue_send(readings, &r, WR_WAIT_FOREVER);
        wr_sleep_ms(3);
    }
    wr_event_set(done, 1);
    return 0;
}
