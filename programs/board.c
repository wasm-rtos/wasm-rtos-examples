/*
 * A pretend board for the programs of this folder: the kernel, every kind
 * of device, and a world that presses the button, turns the bezel and
 * spins the encoder at set times, so each run prints the same.
 *
 * Its devices have the names and chips of the browser simulator
 * (https://wasm-rtos.github.io: "led", "button-a", display "main", an LM75
 * at 0x48 on "i2c0", a GC9A01 on "spi0", the watch's "bezel" and
 * "buttons"), so the same programs run there; the rest ("battery", "dac0",
 * "uart1", "leds", "ow0", "enc0") are models of the parts a board has.
 *
 *   board sd.tar program.wasm...   runs them until all have ended
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../common/file.h"
#include "hw.h"
#include "wasm-rtos/fs.h"
#include "wasm-rtos/os.h"

enum
{
    BUTTON = 0, /* GPIO0, as on the simulator's dev board */
    LED = 2,
    LCD_DC = 4,
    LCD_CS = 5,
    STRIP = 6,
    BUTTONS = 0, /* input devices */
    BEZEL = 1,
    WIDTH = 128,
    HEIGHT = 64,
    DS18B20 = 0x28
};

static uint32_t now(void) { return os_get_tick_ms(); }

/* Pins: levels in an array, as a port writes registers. */
static uint8_t g_levels[16];

static HwStatus pin_configure(void* context, uint32_t pin, uint32_t flags)
{
    (void)context, (void)flags;
    if (pin == BUTTON)
        g_levels[pin] = 1; /* pulled up */
    return HW_STATUS_OK;
}

static HwStatus pin_write(void* context, uint32_t pin, uint8_t level)
{
    (void)context;
    if (pin == LED && g_levels[pin] != level)
        printf("%5u ms  board: led %s\n", now(), level ? "on" : "off");
    g_levels[pin] = level;
    return HW_STATUS_OK;
}

static HwStatus pin_read(void* context, uint32_t pin, uint8_t* out_level)
{
    (void)context;
    *out_level = g_levels[pin];
    return HW_STATUS_OK;
}

/* Display "main": 128x64, one bit a pixel, printed when flushed. */
static uint8_t g_frame[WIDTH * HEIGHT / 8];

static void set_pixel(uint32_t x, uint32_t y, int lit)
{
    uint8_t bit = (uint8_t)(0x80u >> (x % 8u));
    uint8_t* byte = &g_frame[y * (WIDTH / 8) + x / 8u];
    *byte = (uint8_t)(lit ? *byte | bit : *byte & ~bit);
}

static HwStatus display_write(void* context, uint32_t display, uint32_t x, uint32_t y, uint32_t width,
                              uint32_t height, uint32_t format, const void* pixels, uint32_t size)
{
    const uint8_t* bits = (const uint8_t*)pixels;
    uint32_t row_bytes = (width + 7u) / 8u;
    (void)context, (void)display, (void)format, (void)size;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col)
            set_pixel(x + col, y + row, bits[row * row_bytes + col / 8u] & (0x80u >> (col % 8u)));
    return HW_STATUS_OK;
}

static HwStatus display_fill(void* context, uint32_t display, uint32_t x, uint32_t y, uint32_t width,
                             uint32_t height, uint32_t format, uint32_t color)
{
    (void)context, (void)display, (void)format;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col)
            set_pixel(x + col, y + row, color != 0);
    return HW_STATUS_OK;
}

/* Each character is 4 x 8 pixels: '#' when any of them is lit. */
static HwStatus display_flush(void* context, uint32_t display)
{
    (void)context, (void)display;
    printf("%5u ms  board: display \"main\"\n", now());
    for (uint32_t y = 0; y < HEIGHT; y += 8)
    {
        printf("          |");
        for (uint32_t x = 0; x < WIDTH; x += 4)
        {
            int lit = 0;
            for (uint32_t dy = 0; dy < 8; ++dy)
                for (uint32_t dx = 0; dx < 4; ++dx)
                    lit |= g_frame[(y + dy) * (WIDTH / 8) + (x + dx) / 8u] & (0x80u >> ((x + dx) % 8u));
            putchar(lit ? '#' : ' ');
        }
        printf("|\n");
    }
    return HW_STATUS_OK;
}

/* "i2c0": an LM75 at 0x48 reads 23.5 C; a register pointer, then two bytes. */
static HwStatus i2c_transaction(void* context, uint32_t bus, uint32_t address, uint32_t frequency_hz,
                                const HwI2cOp* ops, uint32_t count)
{
    static const uint8_t temperature[2] = {23, 0x80}; /* 23.5 C: whole degrees, then halves in the top bit */
    (void)context, (void)bus, (void)frequency_hz;
    if (address != 0x48)
        return HW_STATUS_NACK;
    for (uint32_t i = 0; i < count; ++i)
        if (ops[i].kind == HW_I2C_READ)
            for (uint32_t k = 0; k < ops[i].length; ++k)
                ops[i].data[k] = temperature[k % 2];
    return HW_STATUS_OK;
}

/* "spi0": the GC9A01's commands while DC is low, their bytes while it is high. */
static HwStatus spi_transaction(void* context, uint32_t bus, uint32_t mode, uint32_t frequency_hz,
                                const HwSpiOp* ops, uint32_t count)
{
    (void)context, (void)bus, (void)mode, (void)frequency_hz;
    for (uint32_t i = 0; i < count; ++i)
        if (ops[i].kind == HW_SPI_WRITE && g_levels[LCD_DC] == 0)
            printf("%5u ms  board: GC9A01 command 0x%02X\n", now(), ops[i].write[0]);
        else if (ops[i].kind == HW_SPI_WRITE)
            printf("%5u ms  board: GC9A01 %u bytes of data\n", now(), ops[i].length);
    return HW_STATUS_OK;
}

/* "ow0": one DS18B20 at 21.5 C; it answers match ROM, convert, read scratchpad and a search. */
static uint64_t g_rom;
static uint8_t g_scratchpad[9] = {0x58, 0x01, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10, 0};
static uint32_t g_search_bit;
static int g_reading;

static HwStatus onewire_transaction(void* context, uint32_t bus, const HwOneWireOp* ops, uint32_t count)
{
    (void)context, (void)bus;
    for (uint32_t i = 0; i < count; ++i)
    {
        if (ops[i].kind == HW_ONEWIRE_RESET)
            g_reading = 0;
        else if (ops[i].kind == HW_ONEWIRE_WRITE && ops[i].data[0] == 0xF0)
            g_search_bit = 0;
        else if (ops[i].kind == HW_ONEWIRE_WRITE && ops[i].data[0] == 0xBE)
            g_reading = 1;
        else if (ops[i].kind == HW_ONEWIRE_READ && g_reading)
            memcpy(ops[i].data, g_scratchpad, ops[i].length < 9 ? ops[i].length : 9);
    }
    return HW_STATUS_OK;
}

/* One step of a search with one device on the bus: its bit, the complement, that bit chosen. */
static HwStatus onewire_triplet(void* context, uint32_t bus, uint8_t direction, uint8_t* out_bits)
{
    uint8_t bit = (uint8_t)((g_rom >> (g_search_bit++ % 64u)) & 1u);
    (void)context, (void)bus, (void)direction;
    *out_bits = (uint8_t)(bit | (!bit << 1) | (bit << 2));
    return HW_STATUS_OK;
}

/* "battery": a 12-bit input at 3700 mV. "dac0": an 8-bit output to 3300 mV, printed. */
static HwStatus adc_read(void* context, uint32_t channel, uint32_t* out_raw)
{
    (void)context, (void)channel;
    *out_raw = 3700u * 4095u / 6600u;
    return HW_STATUS_OK;
}

static HwStatus adc_read_mv(void* context, uint32_t channel, uint32_t* out_mv)
{
    (void)context, (void)channel;
    *out_mv = 3700;
    return HW_STATUS_OK;
}

static HwStatus dac_start(void* context, uint32_t channel)
{
    (void)context, (void)channel;
    return HW_STATUS_OK;
}

static HwStatus dac_write(void* context, uint32_t channel, uint32_t raw)
{
    (void)context, (void)channel;
    printf("%5u ms  board: dac0 at %u of 255 (%u mV)\n", now(), raw, raw * 3300u / 255u);
    return HW_STATUS_OK;
}

static void dac_stop(void* context, uint32_t channel) { (void)context, (void)channel; }

/* PWM on "led": the duty it ends at. */
static uint32_t g_duty, g_duty_changes;

static HwStatus pwm_start(void* context, uint32_t pin, uint32_t frequency_hz, uint32_t duty, uint32_t* out_frequency_hz)
{
    (void)context, (void)pin;
    *out_frequency_hz = frequency_hz;
    g_duty = duty;
    return HW_STATUS_OK;
}

static HwStatus pwm_set_duty(void* context, uint32_t pin, uint32_t duty)
{
    (void)context, (void)pin;
    g_duty = duty, ++g_duty_changes;
    return HW_STATUS_OK;
}

static HwStatus pwm_set_frequency(void* context, uint32_t pin, uint32_t frequency_hz, uint32_t* out_frequency_hz)
{
    (void)context, (void)pin;
    *out_frequency_hz = frequency_hz;
    return HW_STATUS_OK;
}

static void pwm_stop(void* context, uint32_t pin)
{
    (void)context, (void)pin;
    printf("%5u ms  board: pwm on led stopped after %u changes, at %u of 65535\n", now(), g_duty_changes, g_duty);
}

/* "uart1": its TX wired to its RX, so what a program sends comes back. */
static HwStatus uart_configure(void* context, uint32_t uart, uint32_t baud, uint32_t format, uint32_t* out_baud)
{
    (void)context, (void)uart, (void)format;
    *out_baud = baud;
    return HW_STATUS_OK;
}

static HwStatus uart_write(void* context, uint32_t uart, const uint8_t* data, uint32_t size, uint32_t* out_written)
{
    (void)context;
    hw_uart_receive(uart, data, size);
    *out_written = size;
    return HW_STATUS_OK;
}

/* "leds": addressable LEDs, printed as the colors sent. */
static HwStatus pulse_configure(void* context, uint32_t pin, uint32_t flags)
{
    (void)context, (void)pin, (void)flags;
    return HW_STATUS_OK;
}

static HwStatus pulse_send(void* context, uint32_t pin, const uint32_t* items, uint32_t count, uint32_t carrier_hz)
{
    (void)context, (void)pin, (void)items, (void)count, (void)carrier_hz;
    return HW_STATUS_OK; /* the latch: a low time */
}

static HwStatus pulse_send_bits(void* context, uint32_t pin, const uint8_t* data, uint32_t length,
                                const uint32_t timing[4])
{
    (void)context, (void)pin, (void)timing;
    printf("%5u ms  board: leds", now());
    for (uint32_t i = 0; i + 2 < length; i += 3)
        printf(" %02X%02X%02X", data[i + 1], data[i], data[i + 2]); /* sent green, red, blue: shown as RGB */
    printf("\n");
    return HW_STATUS_OK;
}

static void pulse_finish(void* context, uint32_t pin) { (void)context, (void)pin; }

static void pulse_release(void* context, uint32_t pin) { (void)context, (void)pin; }

/* "enc0": an encoder turning one step a millisecond while it is open. */
static int32_t g_count, g_low, g_high;
static int g_counting, g_watching;

static HwStatus counter_start(void* context, uint32_t unit, uint32_t mode, uint32_t filter_ns, uint32_t* out_filter_ns)
{
    (void)context, (void)unit, (void)mode;
    *out_filter_ns = filter_ns;
    g_count = 0, g_counting = 1;
    return HW_STATUS_OK;
}

static HwStatus counter_read(void* context, uint32_t unit, int32_t* out_count)
{
    (void)context, (void)unit;
    *out_count = g_count;
    return HW_STATUS_OK;
}

static HwStatus counter_write(void* context, uint32_t unit, int32_t count)
{
    (void)context, (void)unit;
    g_count = count;
    return HW_STATUS_OK;
}

static HwStatus counter_watch(void* context, uint32_t unit, int32_t low, int32_t high)
{
    (void)context, (void)unit;
    g_low = low, g_high = high, g_watching = 1;
    return HW_STATUS_OK;
}

static void counter_stop(void* context, uint32_t unit) { (void)context, (void)unit, g_counting = 0; }

/* Output of each program, a line at a time with the time and its name. */
static void write_out(void* context, uint32_t task_id, uint32_t fd, const void* data, uint32_t size)
{
    static int line_start = 1;
    const char* text = (const char*)data;
    (void)context, (void)fd;
    for (uint32_t i = 0; i < size; ++i)
    {
        if (line_start)
            printf("%5u ms  %s: ", now(), os_task_get_app_name(os_task_find_by_id(task_id)));
        putchar(text[i]);
        line_start = text[i] == '\n';
    }
}

/* What happens around the programs, at set times. */
static void world(uint32_t ms)
{
    if (ms == 25 || ms == 47) /* the button goes down, and up 5 ms later */
        g_levels[BUTTON] = 0, hw_gpio_edge(BUTTON, HW_GPIO_EDGE_FALLING);
    if (ms == 30 || ms == 52)
        g_levels[BUTTON] = 1, hw_gpio_edge(BUTTON, HW_GPIO_EDGE_RISING);
    if (ms == 20)
        hw_input_rotate(BEZEL, 7 /* REL_DIAL */, 3);
    if (ms == 40)
        hw_input_rotate(BEZEL, 7, -1);
    if (ms == 60 || ms == 70)
        hw_input_key(BUTTONS, 0x161 /* KEY_SELECT */, ms == 60);
    if (g_counting && (++g_count < g_low || g_count > g_high) && g_watching)
        g_watching = 0, hw_counter_event(0);
}

/* The board: its ports and what is on them, by the names programs ask for; a port before what needs it. */
static const HwGpioPort g_gpio = {&hw_gpio_port, NULL, pin_configure, pin_write, pin_read};
static const HwPin g_button = {&hw_pin, "button-a", BUTTON, HW_GPIO_CAN_INPUT | HW_GPIO_CAN_PULL_UP | HW_GPIO_CAN_EDGES, 0};
static const HwPin g_led = {&hw_pin, "led", LED, HW_GPIO_CAN_OUTPUT | HW_GPIO_CAN_PWM, 0};
static const HwPin g_lcd_dc = {&hw_pin, "lcd-dc", LCD_DC, HW_GPIO_CAN_OUTPUT, 0};
static const HwPin g_lcd_cs = {&hw_pin, "lcd-cs", LCD_CS, HW_GPIO_CAN_OUTPUT, 0};
static const HwPin g_leds = {&hw_pin, "leds", STRIP, HW_GPIO_CAN_OUTPUT | HW_GPIO_CAN_PULSE, 0};
static const HwDisplayPort g_display = {&hw_display_port, NULL, display_write, display_fill, display_flush, NULL};
static const HwDisplayInfo g_screen_info = {WIDTH, HEIGHT, HW_DISPLAY_RECTANGLE, HW_DISPLAY_MONO1, 0,
                                            HW_DISPLAY_FORMAT_BIT(HW_DISPLAY_MONO1), 0, 0, 1};
static const HwDisplay g_screen = {&hw_display, "main", 0, &g_screen_info};
static const HwInputInfo g_buttons_info = {HW_INPUT_BUTTONS, 0, 0, 0, 600, 0, 0};
static const HwInputInfo g_bezel_info = {HW_INPUT_ROTARY, 0, 0, 24, 0, 0, 0};
static const HwInput g_buttons = {&hw_input, "buttons", BUTTONS, &g_buttons_info};
static const HwInput g_bezel = {&hw_input, "bezel", BEZEL, &g_bezel_info};
static const HwI2cPort g_i2c = {&hw_i2c_port, NULL, i2c_transaction, NULL};
static const HwI2cBus g_i2c0 = {&hw_i2c_bus, "i2c0", 0, 400000};
static const HwSpiPort g_spi = {&hw_spi_port, NULL, spi_transaction, NULL};
static const HwSpiBus g_spi0 = {&hw_spi_bus, "spi0", 0, 40000000};
static const HwOneWirePort g_onewire = {&hw_onewire_port, NULL, onewire_transaction, onewire_triplet, NULL};
static const HwOneWireBus g_ow0 = {&hw_onewire_bus, "ow0", 0};
static const HwAdcPort g_adc = {&hw_adc_port, NULL, adc_read, adc_read_mv};
static const HwAdcInfo g_battery_info = {12, 6600};
static const HwAdcChannel g_battery = {&hw_adc_channel, "battery", 0, &g_battery_info};
static const HwDacPort g_dac = {&hw_dac_port, NULL, dac_start, dac_write, dac_stop};
static const HwDacInfo g_dac0_info = {8, 3300};
static const HwDacChannel g_dac0 = {&hw_dac_channel, "dac0", 0, &g_dac0_info};
static const HwPwmPort g_pwm = {&hw_pwm_port, NULL, pwm_start, pwm_set_duty, pwm_set_frequency, pwm_stop};
static const HwUartPort g_uart = {&hw_uart_port, NULL, uart_configure, uart_write, NULL};
static const HwUart g_uart1 = {&hw_uart, "uart1", 0, 115200};
static const HwPulsePort g_pulse = {&hw_pulse_port, NULL, pulse_configure, pulse_send, pulse_send_bits, NULL,
                                    pulse_finish, pulse_release, 100};
static const HwCounterPort g_counter = {&hw_counter_port, NULL, counter_start, counter_read, counter_write,
                                        counter_watch, counter_stop};
static const HwCounterInfo g_enc0_info = {HW_COUNTER_QUADRATURE, 0};
static const HwCounter g_enc0 = {&hw_counter, "enc0", 0, &g_enc0_info};

static const WmPart* const g_board_parts[] = {
    &g_gpio.part, &g_button.part, &g_led.part, &g_lcd_dc.part, &g_lcd_cs.part, &g_leds.part,
    &g_display.part, &g_screen.part, &g_buttons.part, &g_bezel.part,
    &g_i2c.part, &g_i2c0.part, &g_spi.part, &g_spi0.part, &g_onewire.part, &g_ow0.part,
    &g_adc.part, &g_battery.part, &g_dac.part, &g_dac0.part, &g_pwm.part, &g_uart.part, &g_uart1.part,
    &g_pulse.part, &g_counter.part, &g_enc0.part,
};
/* A list as one part: the board, listed in the system below. */
static const WmPartList g_board = {&wm_part_list, g_board_parts, WM_COUNT(g_board_parts)};
static const OsOutputPort g_output = {&os_output_port, NULL, write_out};

int main(int argc, char** argv)
{
    OsTaskHandle tasks[8];
    uint8_t* bytes[8];
    uint32_t size = 0, count = 0;
    uint8_t* image = argc >= 3 ? read_file(argv[1], &size) : NULL;
    int running = 1;
    /* The system: the kernel's parts, the card (read at start, so a part made here), the board. */
    const OsTar card = {&os_tar, "/sd", image, size};
    const WmPart* const parts[] = {
        &wm_fast, /* the register loop: programs 2-3 times faster (they run without it too) */
        &os_all_objects, &os_wasi.part, &g_output.part,
        &os_processes, /* spawn starts a child from the card */
        &card.part, &g_board.part,
    };

    if (argc < 3 || argc > 10 || !image)
        return printf("usage: board sd.tar program.wasm...\n"), 1;
    if (os_init(parts, WM_COUNT(parts)) != OS_STATUS_OK)
        return printf("part %s: %s\n", (*wm_part_failed())->name, os_get_last_error_result()), 1;
    /* The sensor's ROM code: family, a serial number, its CRC. */
    {
        uint8_t code[7] = {DS18B20, 0x00, 0x00, 0x56, 0x34, 0x12, 0x00};
        for (int i = 6; i >= 0; --i)
            g_rom = g_rom << 8 | code[i];
        g_rom |= (uint64_t)hw_onewire_crc8(code, 7) << 56;
    }
    g_scratchpad[8] = hw_onewire_crc8(g_scratchpad, 8);

    for (int i = 2; i < argc; ++i, ++count)
        if (!(bytes[count] = read_file(argv[i], &size)) ||
            os_task_create(&tasks[count], bytes[count], size, "_start", argv[i], 0, OS_TASK_PRIORITY_NORMAL) != OS_STATUS_OK)
            return printf("%s does not start (%d): %s\n", argv[i], (int)os_get_last_error_status(),
                          os_get_last_error_result() ? os_get_last_error_result() : "-"), 1;

    while (running && now() < 5000)
    {
        running = 0;
        for (uint32_t i = 0; i < count; ++i)
            running |= os_task_get_state(tasks[i]) != OS_TASK_DEAD;
        if (os_schedule() == OS_STATUS_NO_READY_TASKS)
        {
            os_tick(1);
            world(now());
        }
    }
    for (uint32_t i = 0; i < count; ++i)
    {
        printf("%s ended with %u\n", os_task_get_app_name(tasks[i]), os_task_get_exit_code(tasks[i]));
        os_task_delete(tasks[i]);
        free(bytes[i]);
    }
    os_shutdown();
    free(image);
    return 0;
}
