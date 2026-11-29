/* Starts another program from the card with arguments, and waits for its exit code. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("spawn");

int main(void)
{
    wr_str args[3] = {wr_cstr("child"), wr_cstr("one"), wr_cstr("two")};
    int32_t child = wr_spawn_path_cstr("/sd/apps/child.wasm", args, 3, 0, 0);
    if (child < 0)
        return printf("no child: %d\n", (int)child), 1;
    printf("child ended with %d\n", (int)wr_wait(child, WR_WAIT_FOREVER));
    wr_close(child);
    return 0;
}
