/* Plain C through WASI: output, time, sleeping, arguments and a file from the card. */
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include "wasm-rtos.h"

WR_APP_NAME("hello");

int main(void)
{
    struct timespec start, end;
    char line[64];
    FILE* file = fopen("/sd/hello.txt", "r");
    clock_gettime(CLOCK_MONOTONIC, &start);
    printf("hello from a .wasm file\n");
    if (file && fgets(line, sizeof line, file))
        printf("/sd/hello.txt says: %s", line);
    if (file)
        fclose(file);
    usleep(20000); /* 20 ms: only this program waits */
    clock_gettime(CLOCK_MONOTONIC, &end);
    printf("slept %ld ms\n", (long)((end.tv_sec - start.tv_sec) * 1000 + (end.tv_nsec - start.tv_nsec) / 1000000));
    return 0;
}
