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

static int64_t pin_configure(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    uint32_t pin = args[0];
    if (pin == BUTTON)
        g_levels[pin] = 1; /* pulled up */
    return 0;
}

static int64_t pin_write(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    uint32_t pin = args[0];
    uint8_t level = (uint8_t)args[1];
    if (pin == LED && g_levels[pin] != level)
        printf("%5u ms  board: led %s\n", now(), level ? "on" : "off");
    g_levels[pin] = level;
    return 0;
}

static int64_t pin_read(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    uint32_t pin = args[0];
    return g_levels[pin];
}

/* Display "main": 128x64, one bit a pixel, printed when flushed. */
static uint8_t g_frame[WIDTH * HEIGHT / 8];

static void set_pixel(uint32_t x, uint32_t y, int lit)
{
    uint8_t bit = (uint8_t)(0x80u >> (x % 8u));
    uint8_t* byte = &g_frame[y * (WIDTH / 8) + x / 8u];
    *byte = (uint8_t)(lit ? *byte | bit : *byte & ~bit);
}

static int64_t display_write(const WmObject* self, uint32_t method, const uint32_t* args)
{
    const uint8_t* bits = (const uint8_t*)wm_args_pointer(args + 6);
    uint32_t x = args[1], y = args[2], width = args[3], height = args[4];
    uint32_t row_bytes = (width + 7u) / 8u;
    (void)self, (void)method;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col)
            set_pixel(x + col, y + row, bits[row * row_bytes + col / 8u] & (0x80u >> (col % 8u)));
    return 0;
}

static int64_t display_fill(const WmObject* self, uint32_t method, const uint32_t* args)
{
    uint32_t x = args[1], y = args[2], width = args[3], height = args[4], color = args[6];
    (void)self, (void)method;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col)
            set_pixel(x + col, y + row, color != 0);
    return 0;
}

/* Each character is 4 x 8 pixels: '#' when any of them is lit. */
static int64_t display_flush(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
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
    return 0;
}

/*
 * The buses' ports are objects too (wm.h, WmObject): one call a transaction, args (bus, then what the bus
 * needs, then count and the ops array), as hw.h says.
 * "i2c0": an LM75 at 0x48 reads 23.5 C; a register pointer, then two bytes.
 */
static int64_t i2c_transaction(const WmObject* self, uint32_t method, const uint32_t* args)
{
    static const uint8_t temperature[2] = {23, 0x80}; /* 23.5 C: whole degrees, then halves in the top bit */
    uint32_t address = args[1], count = args[3];
    const HwI2cOp* ops = (const HwI2cOp*)wm_args_pointer(args + 4);
    (void)self, (void)method;
    if (address != 0x48)
        return -WM_ENACK;
    for (uint32_t i = 0; i < count; ++i)
        if (ops[i].kind == HW_I2C_READ)
            for (uint32_t k = 0; k < ops[i].length; ++k)
                ops[i].data[k] = temperature[k % 2];
    return 0;
}

/* "spi0": the GC9A01's commands while DC is low, their bytes while it is high. */
static int64_t spi_transaction(const WmObject* self, uint32_t method, const uint32_t* args)
{
    uint32_t count = args[3];
    const HwSpiOp* ops = (const HwSpiOp*)wm_args_pointer(args + 4);
    (void)self, (void)method;
    for (uint32_t i = 0; i < count; ++i)
        if (ops[i].kind == HW_SPI_WRITE && g_levels[LCD_DC] == 0)
            printf("%5u ms  board: GC9A01 command 0x%02X\n", now(), ops[i].write[0]);
        else if (ops[i].kind == HW_SPI_WRITE)
            printf("%5u ms  board: GC9A01 %u bytes of data\n", now(), ops[i].length);
    return 0;
}

/* "ow0": one DS18B20 at 21.5 C; it answers match ROM, convert, read scratchpad and a search. */
static uint64_t g_rom;
static uint8_t g_scratchpad[9] = {0x58, 0x01, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10, 0};
static uint32_t g_search_bit;
static int g_reading;

static int64_t onewire_transaction(const WmObject* self, uint32_t method, const uint32_t* args)
{
    uint32_t count = args[1];
    const HwOneWireOp* ops = (const HwOneWireOp*)wm_args_pointer(args + 2);
    (void)self, (void)method;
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
    return 0;
}

/* One step of a search with one device on the bus: its bit, the complement, that bit chosen. */
static int64_t onewire_triplet(const WmObject* self, uint32_t method, const uint32_t* args)
{
    uint8_t bit = (uint8_t)((g_rom >> (g_search_bit++ % 64u)) & 1u);
    (void)self, (void)method, (void)args;
    return bit | (!bit << 1) | (bit << 2);
}

/*
 * The ports below are objects (wm.h, WmObject): each method reads its
 * arguments from args and returns its answer (hw.h says which).
 * "battery": a 12-bit input at 3700 mV. "dac0": an 8-bit output to 3300 mV, printed.
 */
static int64_t adc_read(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    return 3700u * 4095u / 6600u;
}

static int64_t adc_read_mv(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    return 3700;
}

static int64_t dac_write(const WmObject* self, uint32_t method, const uint32_t* args)
{
    uint32_t raw = args[1];
    (void)self, (void)method;
    printf("%5u ms  board: dac0 at %u of 255 (%u mV)\n", now(), raw, raw * 3300u / 255u);
    return 0;
}

/* A method with nothing to do: answers 0 (dac's stop, pwm's set_frequency at the frequency asked). */
static int64_t done(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
    return 0;
}

/* PWM on "led": the duty it ends at. */
static uint32_t g_duty, g_duty_changes;

static int64_t pwm_start(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    g_duty = args[2];
    return 0; /* at the frequency asked */
}

static int64_t pwm_set_duty(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    g_duty = args[1], ++g_duty_changes;
    return 0;
}

static int64_t pwm_stop(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
    printf("%5u ms  board: pwm on led stopped after %u changes, at %u of 65535\n", now(), g_duty_changes, g_duty);
    return 0;
}

/* "uart1": its TX wired to its RX, so what a program sends comes back. */
static int64_t uart_configure(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    return args[1];
}

static int64_t uart_write(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    hw_uart_receive(args[0], (const uint8_t*)wm_args_pointer(args + 1), args[1 + WM_POINTER_CELLS]);
    return args[1 + WM_POINTER_CELLS];
}

/* "leds": addressable LEDs, printed as the colors sent. */
/* configure, send (the latch: a low time), finish and release: done. */
static int64_t pulse_send_bits(const WmObject* self, uint32_t method, const uint32_t* args)
{
    const uint8_t* data = (const uint8_t*)wm_args_pointer(args + 1);
    uint32_t length = args[1 + WM_POINTER_CELLS];
    (void)self, (void)method;
    printf("%5u ms  board: leds", now());
    for (uint32_t i = 0; i + 2 < length; i += 3)
        printf(" %02X%02X%02X", data[i + 1], data[i], data[i + 2]); /* sent green, red, blue: shown as RGB */
    printf("\n");
    return 0;
}

/* 100 ns a tick. */
static int64_t pulse_resolution(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
    return 100;
}

/* "enc0": an encoder turning one step a millisecond while it is open. */
static int32_t g_count, g_low, g_high;
static int g_counting, g_watching;

static int64_t counter_start(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    g_count = 0, g_counting = 1;
    return args[2]; /* the filter as asked */
}

/* The count as an i64's low 32 bits (hw.h): any count, as no error is below 0 there. */
static int64_t counter_read(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
    return (uint32_t)g_count;
}

static int64_t counter_write(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    g_count = (int32_t)args[1];
    return 0;
}

static int64_t counter_watch(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method;
    g_low = (int32_t)args[1], g_high = (int32_t)args[2], g_watching = 1;
    return 0;
}

static int64_t counter_stop(const WmObject* self, uint32_t method, const uint32_t* args)
{
    (void)self, (void)method, (void)args;
    g_counting = 0;
    return 0;
}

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
static const WmMethodCall g_pins[] = {pin_configure, pin_write, pin_read};
static const WmObject g_gpio = {&hw_gpio_port, g_pins};
static const HwPin g_button = {&hw_pin, "button-a", BUTTON, HW_GPIO_CAN_INPUT | HW_GPIO_CAN_PULL_UP | HW_GPIO_CAN_EDGES, 0};
static const HwPin g_led = {&hw_pin, "led", LED, HW_GPIO_CAN_OUTPUT | HW_GPIO_CAN_PWM, 0};
static const HwPin g_lcd_dc = {&hw_pin, "lcd-dc", LCD_DC, HW_GPIO_CAN_OUTPUT, 0};
static const HwPin g_lcd_cs = {&hw_pin, "lcd-cs", LCD_CS, HW_GPIO_CAN_OUTPUT, 0};
static const HwPin g_leds = {&hw_pin, "leds", STRIP, HW_GPIO_CAN_OUTPUT | HW_GPIO_CAN_PULSE, 0};
static const WmMethodCall g_display_calls[] = {display_write, display_fill, display_flush, NULL};
static const WmObject g_display = {&hw_display_port, g_display_calls};
static const HwDisplayInfo g_screen_info = {WIDTH, HEIGHT, HW_DISPLAY_RECTANGLE, HW_DISPLAY_MONO1, 0,
                                            HW_DISPLAY_FORMAT_BIT(HW_DISPLAY_MONO1), 0, 0, 1};
static const HwDisplay g_screen = {&hw_display, "main", 0, &g_screen_info};
static const HwInputInfo g_buttons_info = {HW_INPUT_BUTTONS, 0, 0, 0, 600, 0, 0};
static const HwInputInfo g_bezel_info = {HW_INPUT_ROTARY, 0, 0, 24, 0, 0, 0};
static const HwInput g_buttons = {&hw_input, "buttons", BUTTONS, &g_buttons_info};
static const HwInput g_bezel = {&hw_input, "bezel", BEZEL, &g_bezel_info};
static const WmMethodCall g_i2c_calls[] = {i2c_transaction, NULL};
static const WmObject g_i2c = {&hw_i2c_port, g_i2c_calls};
static const HwI2cBus g_i2c0 = {&hw_i2c_bus, "i2c0", 0, 400000};
static const WmMethodCall g_spi_calls[] = {spi_transaction, NULL};
static const WmObject g_spi = {&hw_spi_port, g_spi_calls};
static const HwSpiBus g_spi0 = {&hw_spi_bus, "spi0", 0, 40000000};
static const WmMethodCall g_onewire_calls[] = {onewire_transaction, onewire_triplet, NULL};
static const WmObject g_onewire = {&hw_onewire_port, g_onewire_calls};
static const HwOneWireBus g_ow0 = {&hw_onewire_bus, "ow0", 0};
static const WmMethodCall g_adc_calls[] = {adc_read, adc_read_mv};
static const WmObject g_adc = {&hw_adc_port, g_adc_calls};
static const HwAdcInfo g_battery_info = {12, 6600};
static const HwAdcChannel g_battery = {&hw_adc_channel, "battery", 0, &g_battery_info};
static const WmMethodCall g_dac_calls[] = {NULL, dac_write, done};
static const WmObject g_dac = {&hw_dac_port, g_dac_calls};
static const HwDacInfo g_dac0_info = {8, 3300};
static const HwDacChannel g_dac0 = {&hw_dac_channel, "dac0", 0, &g_dac0_info};
static const WmMethodCall g_pwm_calls[] = {pwm_start, pwm_set_duty, done, pwm_stop};
static const WmObject g_pwm = {&hw_pwm_port, g_pwm_calls};
static const WmMethodCall g_uart_calls[] = {uart_configure, uart_write, NULL};
static const WmObject g_uart = {&hw_uart_port, g_uart_calls};
static const HwUart g_uart1 = {&hw_uart, "uart1", 0, 115200};
static const WmMethodCall g_pulse_calls[] = {done, done, pulse_send_bits, NULL, done, done, pulse_resolution};
static const WmObject g_pulse = {&hw_pulse_port, g_pulse_calls};
static const WmMethodCall g_counter_calls[] = {counter_start, counter_read, counter_write, counter_watch, counter_stop};
static const WmObject g_counter = {&hw_counter_port, g_counter_calls};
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
        &wm_loop_tape, /* the loop programs run in: the tape, the fast one; wm_loop_place is the small one */
        &os_all_objects, &os_wasi.part, &g_output.part,
        &os_processes, /* spawn starts a child from the card */
        &card.part, &g_board.part,
    };

    if (argc < 3 || argc > 10 || !image)
        return printf("usage: board sd.tar program.wasm...\n"), 1;
    if (os_init(parts, WM_COUNT(parts)) != 0)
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
            os_task_create(&tasks[count], bytes[count], size, "_start", argv[i], 0, OS_TASK_PRIORITY_NORMAL) != 0)
            return printf("%s does not start (%d): %s\n", argv[i], (int)os_get_last_error_status(),
                          os_get_last_error_result() ? os_get_last_error_result() : "-"), 1;

    while (running && now() < 5000)
    {
        running = 0;
        for (uint32_t i = 0; i < count; ++i)
            running |= os_task_get_state(tasks[i]) != OS_TASK_DEAD;
        if (os_schedule() == -WM_EEMPTY)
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
