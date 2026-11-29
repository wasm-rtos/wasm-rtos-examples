/* Started by spawn.c: prints its arguments and returns how many there were. */
#include <stdio.h>

#include "wasm-rtos.h"

WR_APP_NAME("child");

int main(int argc, char** argv)
{
    for (int i = 0; i < argc; ++i)
        printf("argument %d: %s\n", i, argv[i]);
    return argc;
}
