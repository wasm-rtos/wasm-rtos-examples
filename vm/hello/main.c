/*
 * The interpreter alone: load a module, instantiate it, call what it
 * exports. Four calls are the whole of it.
 */
#include <stdio.h>

#include "../../common/file.h"
#include "wm.h"

int main(int argc, char** argv)
{
    /* The engine's texts of errors, for the messages below: a host that prints none lists none. */
    wm_part_attach(&wm_error_texts.part);
    /* The loop programs run in, a part: the tape, the fast one. wm_loop_place is the small one, for an Uno. */
    wm_part_attach(&wm_loop_tape);
    uint32_t size = 0, args[2] = {2, 3}, result = 0;
    uint8_t* bytes = read_file(argc > 1 ? argv[1] : "program.wasm", &size);
    WmStore* store = wm_store_new(NULL);                         /* what the program makes is the store's */
    WmRuntime* runtime = wm_runtime_new(store, 16 * 1024, 256); /* a stack of values and frames, for calls */
    WmModule* module = NULL;
    WmInstance* instance = NULL;
    WmExtern add, fib;
    int r;

    if (!bytes)
        return printf("no program\n"), 1;
    if ((r = wm_module_load(&module, store, bytes, size)) ||                   /* parse and check */
        (r = wm_instance_new(&instance, store, module, runtime, NULL, NULL)) || /* memory, globals: a running copy */
        (r = wm_instance_export(instance, "add", 3, &add)) || (r = wm_instance_export(instance, "fib", 3, &fib)))
        return printf("load: %s\n", wm_reason_text(wm_last_reason())), 1;

    if ((r = wm_call(runtime, add.as.func, args, &result)))
        return printf("add: %s\n", wm_reason_text(wm_last_reason())), 1;
    printf("add(2, 3) = %u\n", result);
    args[0] = 20;
    if ((r = wm_call(runtime, fib.as.func, args, &result)))
        return printf("fib: %s\n", wm_reason_text(wm_last_reason())), 1;
    printf("fib(20) = %u\n", result);

    wm_store_free(store); /* the runtime, module, instance and memory together */
    free(bytes);
    return result != 6765;
}
