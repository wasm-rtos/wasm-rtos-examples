# wasm-rtos-examples

**Small, complete programs that show how the parts of wasm-rtos fit
together**, from the interpreter alone up to the operating system with
devices. Each example is one host (`main.c`, for your computer) and the
WebAssembly program it runs (`program.c`, built as `program.wasm` beside
it), and each runs in CI, so what you read here works.

```
 programs (.wasm)        any language that compiles to WebAssembly
 ─────────────────────────────────────────────────────────────────────
 wasm-rtos               tasks, priorities, queues, timers, files, sleep
 (the kernel)            ── optional: a host of your own can stand here
 ─────────────────────────────────────────────────────────────────────
 wasm-rtos-hw            pins, buses, displays, serial ports … by name,
 (the devices)           one owner at a time        ── optional
 ─────────────────────────────────────────────────────────────────────
 wasm-rtos-vm            loads and runs WebAssembly: fuel, stops,
 (the interpreter)       snapshots, paged memory, WASI without files
 ─────────────────────────────────────────────────────────────────────
 your board              a clock, an output, the devices' registers
```

Each layer only needs the one below it. Take the interpreter alone for a
scripting engine, add the devices and a simple host for a mini OS on a
small board, or take all three.

## The examples

| Example | Layers | What it shows |
|---|---|---|
| [`vm/hello`](vm/hello) | vm | Load a module, call what it exports: four calls |
| [`vm/host-call`](vm/host-call) | vm | A program calls functions of the host: how anything reaches the outside |
| [`vm/slices`](vm/slices) | vm | Two programs at once with no operating system: fuel and `wm_yield` make a scheduler of a few lines |
| [`vm/wasi`](vm/wasi) | vm | An ordinary C program with `printf`, built for WASI, run by the interpreter alone |
| [`mini-os`](mini-os) | vm + hw | A mini OS of the interpreter, the devices and the simple host: a program blinks a pin and waits for a button; also built for an AVR |
| [`rtos/tasks`](rtos/tasks) | vm + hw + kernel | Two tasks of one program fed through a queue, their output marked with who wrote it |
| [`rtos/devices`](rtos/devices) | vm + hw + kernel | A board with a pin and a button shared by two programs: one blinks on a timer, the other sleeps until the button's interrupt |
| [`rtos/dylink`](rtos/dylink) | vm + hw + kernel + dylink | A program and the shared library it needs (`clang -pie`, `-shared`), a process per task with the library's data of its own; a task saved after its first line goes on in another, library and all |

What they print, from CI:

```
vm/slices
    0 ms  program 1: round 1 done
    0 ms  program 2: round 1 done
    5 ms  program 1: round 2 done
   10 ms  program 1: round 3 done
   10 ms  program 2: round 2 done
   15 ms  program 1: ended with 169 after 214 slices
   20 ms  program 2: round 3 done
   30 ms  program 2: ended with 40 after 424 slices

rtos/dylink
[task 1] round 1 done
[task 2] round 1 done
...
tasks 1 and 2 exited with 3 and 3: lines each counted for itself
[task 3] round 1 done
task 3 saved after its first line (166 bytes) and deleted
[task 4] round 2 done
[task 4] round 3 done
task 4 went on from the snapshot and exited with 3: the library's count came with it

rtos/devices
    0 ms  [button] "led" is in use by another program
   10 ms  [blinker] led on
   20 ms  [blinker] led off
   26 ms  [button] pressed (1)
   30 ms  [blinker] led on
   ...
```

## Programs, a topic each

Programs for wasm-rtos, one for each part of what a program can call
([the list of calls](https://github.com/wasm-rtos/wasm-rtos#programs)).
They run on [`programs/board.c`](programs/board.c), a pretend board with
every kind of device and a world that presses its button, turns its bezel
and spins its encoder at set times, so each run prints the same. Its
devices have the names and chips of the browser simulator at
<https://wasm-rtos.github.io>: the programs marked in the last column use
only what it has (its dev board, or its watch for `input`), so their
`.wasm` can be dropped on the page.

| Program | Shows | Simulator |
|---|---|---|
| [`hello`](programs/hello.c) | `printf`, time, sleeping, a file from the card | yes |
| [`wait`](programs/wait.c) | waiting for a button and a timer at once | yes |
| [`timers`](programs/timers.c) | a periodic timer and a one-shot | yes |
| [`sensor`](programs/sensor.c) + [`logger`](programs/logger.c) | two programs: a named queue, a mutex, an event group | yes |
| [`spawn`](programs/spawn.c) | starting [`/sd/apps/child.wasm`](programs/sd/apps/child.c) with arguments, its exit code | with the child on the card |
| [`pins`](programs/pins.c) | the LED lit while the button is held | yes |
| [`display`](programs/display.c) | drawing on a display by rectangles | yes |
| [`input`](programs/input.c) | a bezel and buttons, as on a watch | yes (watch) |
| [`i2c`](programs/i2c.c) | an LM75 temperature sensor, a register read | yes |
| [`spi`](programs/spi.c) | commands and pixels to a GC9A01 panel | yes |
| [`analog`](programs/analog.c) | an analog input in millivolts, an analog output | |
| [`pwm`](programs/pwm.c) | the LED faded in | |
| [`uart`](programs/uart.c) | a line out of a serial port and back | |
| [`pulse`](programs/pulse.c) | eight addressable LEDs (WS2812) | |
| [`onewire`](programs/onewire.c) | DS18B20 sensors found by a search and read | |
| [`counter`](programs/counter.c) | an encoder counted by hardware, waited for | |

What some of them print, from CI:

```
programs/sensor+logger
    0 ms  logger: reading 1, taken at 0 ms
    3 ms  logger: reading 4, taken at 3 ms
    ...
   15 ms  logger: the sensor is done

programs/display
    0 ms  board: display "main"
          |################################|
          |#                              #|
          |#   ########                   #|
          |#   ########        ##         #|
          |#   ########                   #|
          |#   ########                   #|
          |#                              #|
          |################################|

programs/onewire
    0 ms  onewire: sensor f200123456000028: 21.500 C
```

## The simulator's programs

The browser simulator at <https://wasm-rtos.github.io> puts these under
`/sd/examples` on every start (this repository is its `examples`
submodule). They run on its dev board, and on `programs/board.c` in CI for
their first 5 s.

| Program | Shows |
|---|---|
| [`tour`](simulator/tour.c) | what every board has: its own file, a computation, 256 KB of paged memory, the LED on time, a child process, the button; it prints only what must be the same everywhere, so its output on the page and on an ESP32 can be compared line by line |
| [`watchface`](simulator/watchface.c) | a watch face for any device profile: it asks the display for its size, shape and format, and uses the inputs there are |
| [`i2cscan`](simulator/i2cscan.c) | the devices on an I2C bus, as `i2cdetect` lists them |
| [`thermodial`](simulator/thermodial.c) | an LM75 on I2C read, a round GC9A01 on SPI drawn by the program's own driver |
| [`sketch`](simulator/sketch.ino) | an Arduino sketch, built with the Arduino core of [wasm-rtos-libraries](https://github.com/wasm-rtos/wasm-rtos-libraries): the LED blinks, the button counts presses through an interrupt, `Wire` reads the LM75 |

## Running them

```sh
git clone --recursive https://github.com/wasm-rtos/wasm-rtos-examples
cd wasm-rtos-examples
./build.sh                  # every example
./build.sh vm/slices        # one
```

Each program's `.wasm` (and a library's `.so`) is kept next to its source, so a C compiler for your
computer is all you need: without a WebAssembly toolchain `build.sh` runs
those. To build the programs too, you need a clang that targets
WebAssembly with a WASI sysroot (and its clang++ with libc++ for the
sketch): the
[WASI SDK](https://github.com/WebAssembly/wasi-sdk) (set `WASM_CC` to its
`clang` and `WASI_SYSROOT` to its `share/wasi-sysroot`), or on macOS
`brew install llvm wasi-libc`, which `build.sh` finds by itself. The AVR
build of the mini OS needs `avr-gcc` and is skipped without it.

The hosts are built with AddressSanitizer and UBSan: an example is also a
test.

## Where to go next

- [wasm-rtos-vm](https://github.com/wasm-rtos/wasm-rtos-vm): the
  interpreter's API (`wm.h`, `wm_wasi.h`) and its options for small chips.
- [wasm-rtos-hw](https://github.com/wasm-rtos/wasm-rtos-hw): every device,
  and how to write the port of a board.
- [wasm-rtos](https://github.com/wasm-rtos/wasm-rtos): the kernel, the ABI
  programs use (`program/wasm-rtos.h`, `docs/abi.md`) and porting it.
- [wasm-rtos-dylink](https://github.com/wasm-rtos/wasm-rtos-dylink):
  `dylink.0` shared libraries, a loader of the kernel (`os_dylink_loader`).

## License

Public domain, as the rest of wasm-rtos.
