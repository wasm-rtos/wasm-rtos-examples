/* The LED faded in by PWM: the same duty means the same on every chip. */
#include "wasm-rtos.h"

WR_APP_NAME("pwm");

int main(void)
{
    int32_t led = wr_pwm_open_cstr("led", 1000, 0);
    if (led < 0)
        return 1;
    for (uint32_t duty = 0; duty <= WR_PWM_DUTY_MAX; duty += 4096)
    {
        wr_pwm_set_duty(led, duty);
        wr_sleep_ms(2);
    }
    wr_pwm_set_duty(led, WR_PWM_DUTY_MAX);
    return 0;
}
