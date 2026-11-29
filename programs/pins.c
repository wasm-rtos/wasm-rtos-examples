/* The LED lit while the button is held: asleep until the pin changes. */
#include "wasm-rtos.h"

WR_APP_NAME("pins");

int main(void)
{
    int32_t button = wr_gpio_open_cstr("button-a", WR_GPIO_PULL_UP | WR_GPIO_ACTIVE_LOW);
    int32_t led = wr_gpio_open_cstr("led", WR_GPIO_OUTPUT);
    int changes = 0;
    if (button < 0 || led < 0)
        return 1;
    wr_gpio_watch(button, WR_GPIO_RISING | WR_GPIO_FALLING);
    while (changes < 4) /* two presses */
    {
        wr_wait_any(&button, 1, WR_WAIT_FOREVER);
        changes += wr_gpio_events(button);
        wr_gpio_set(led, (uint32_t)wr_gpio_get(button));
    }
    return 0;
}
