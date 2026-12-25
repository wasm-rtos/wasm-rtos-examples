/* The mini OS's size on an AVR (CI builds it for an ATmega2560: it does not fit an Uno's 32 KB): main.c's system with a port of its pins left to the board. */
#include "hw_host_single.h"
#include "wm_wasi.h"
#include <avr/pgmspace.h>
#include "program.wasm.h" /* made by ../build.sh from program.c */

static volatile uint32_t g_ms;
/* The board's gpio port (hw.h): configure and write answer 0, read 1. */
static int64_t pin_done(const WmObject* self, uint32_t method, const uint32_t* args) { (void)self, (void)method, (void)args; return 0; }
static int64_t pin_read(const WmObject* self, uint32_t method, const uint32_t* args) { (void)self, (void)method, (void)args; return 1; }
static uint32_t now_ms(void) { return g_ms; }

/* WASI output dropped (a port sends it to a serial line). */
static const WmWasiHost g_wasi = {0};
static int resolve(void* c, const char* m, uint32_t ml, const char* n, uint32_t nl, uint8_t k, WmExtern* out)
{
    int r = wm_wasi_resolve(&g_wasi, m, ml, n, nl, &out->as.func);
    if (r || out->as.func)
    {
        out->kind = WM_EXTERN_FUNC;
        return r;
    }
    return hw_single_resolve(c, m, ml, n, nl, k, out);
}

int main(void)
{
    static const WmMethodCall pins[] = {pin_done, pin_done, pin_read};
    static const WmObject gpio = {&hw_gpio_port, pins};
    static const HwPin led = {&hw_pin, "led", 13, HW_GPIO_CAN_OUTPUT, 0};
    static const HwPin button = {&hw_pin, "button", 2, HW_GPIO_CAN_INPUT | HW_GPIO_CAN_PULL_UP | HW_GPIO_CAN_EDGES, 0};
    static const WmPart* const parts[] = {&wm_loop_place, &gpio.part, &led.part, &button.part};
    WmModule* module;
    WmInstance* instance;
    /* The program's store (vm decision 25): its runtime, module, instance and memory. */
    WmStore* store = wm_store_new(0);
    WmRuntime* runtime = wm_runtime_new(store, 256, 8);
    WmExtern entry;
    uint32_t result = 0;
    int r;
    hw_single_init(now_ms, 0);
    if (wm_parts_attach(parts, WM_COUNT(parts)) || wm_module_load(&module, store, program_wasm, program_wasm_len) ||
        wm_instance_new(&instance, store, module, runtime, resolve, 0) ||
        wm_instance_export(instance, "app_main", 8, &entry))
        return 1;
    hw_single_enter(1, runtime, wm_instance_memory(instance));
    wm_set_fuel(runtime, 100);
    for (r = wm_call(runtime, entry.as.func, 0, &result); r == WM_STOP_FUEL; r = wm_resume(runtime, &result))
    {
        hw_drivers_poll();
        wm_set_fuel(runtime, 100);
    }
    return (int)result;
}
