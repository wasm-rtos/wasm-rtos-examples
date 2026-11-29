/* A serial port: send a line, then read what comes back (on this board TX is wired to RX). */
#include <stdio.h>

#include "wasm-rtos.h"
#include "wasm-rtos-devices.h"

WR_APP_NAME("uart");

int main(void)
{
    static const char hello[] = "hello over uart1\n";
    char line[32] = {0};
    int32_t port = wr_uart_open_cstr("uart1", 115200, 0);
    if (port < 0)
        return 1;
    wr_uart_write_all(port, hello, sizeof hello - 1, 100);
    wr_wait_any(&port, 1, 100);
    wr_uart_read(port, line, sizeof line - 1);
    printf("came back: %s", line);
    return 0;
}
