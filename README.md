# Mini-OS

A small operating system for the **Arduino Uno**, with a cooperative
multitasking C kernel written from scratch, a round-robin task scheduler, an
application framework and a built-in System Monitor / task manager, all in
2 KB of SRAM.

It runs six apps on a 128×128 OLED and is driven by a single rotary
encoder: Calculator, Clock, Stopwatch, Notes (saved to EEPROM), Flappy
Bird and System Monitor.

## Features

* **Custom cooperative kernel.** Fixed-capacity round-robin scheduler with
  periodic, one-shot and delayed tasks; suspend/resume/terminate; five task
  states; protected essential tasks; generation-tagged task ids. No RTOS
  and no heap.
* **Rollover-safe timing.** All deadlines survive the `millis()` wrap after
  49.7 days, and this is unit-tested at `UINT32_MAX`.
* **Instrumented.** Per-task run count, last/max/total execution time and
  worst dispatch latency; a windowed CPU-utilisation estimate; scheduler
  overhead per pass.
* **Application framework.** Apps are flash-resident tables of lifecycle
  callbacks (`onInit/onStart/onUpdate/onInput/onRender/onExit`). Adding an
  app needs no kernel or launcher changes.
* **System Monitor / task manager.** Uptime, CPU estimate, task list, per-task
  statistics, SRAM figures with stack-painting peak detection, and
  suspend/resume of non-essential tasks from the encoder.
* **Hardware-independent core.** The kernel, scheduler and framework compile
  on a PC; 103 host unit tests run on simulated time.
* **Leaner than the original.** It has more free SRAM than the original
  single-file sketch (1200 vs 665 bytes), even with the kernel added.

## Hardware

| Part                         | Connection                         |
|------------------------------|------------------------------------|
| Arduino Uno R3 (ATmega328P)  | –                                  |
| SH1107 128×128 OLED (I2C)    | SDA → A4, SCL → A5, VCC 5V, GND    |
| KY-040 rotary encoder        | CLK → D2 (INT0), DT → D3, SW → D4  |
| Passive buzzer               | D8                                 |
| On-board LED "L"             | D13 (heartbeat task; no wiring)    |

The wiring is identical to the original project and to `diagram.json`.

## Controls

| Input                     | Action                                               |
|---------------------------|------------------------------------------------------|
| Rotate                    | move / change value                                  |
| Short press               | select / app-specific action                         |
| Hold ≥ 0.5 s, then release| back to the menu (Notes saves first), from any app   |

App specifics: **Calculator**: rotate edits the field, press moves to the next field
(A → operator → B). **Clock**: press toggles set mode, rotate ±1 min.
**Stopwatch**: press start/pause, rotate while paused resets. **Notes**:
rotate changes the character, press moves to the next one (64 characters,
EEPROM). **Flappy Bird**: press to start/flap/retry.

## Architecture

```
  Apps            Launcher · Calculator · Clock · Stopwatch · Notes · Flappy · SysMon
                   (AppDescriptor in flash + static state; logic in *_logic.h)
  ────────────────────────────────────────────────────────────────────────────────
  Framework       AppManager: registry, lifecycle, input dispatch, redraw requests
  ────────────────────────────────────────────────────────────────────────────────
  Kernel          kernel (system tasks, event routing, app switching)
                  scheduler (round robin, task table, statistics)   timing.h
  ─────────────── KernelHal { millis, micros, pollInput, drawFrame } ─────────────
  Drivers         display (U8g2 page mode) · input (encoder ISR, button) · sysmem
  ────────────────────────────────────────────────────────────────────────────────
  Hardware        ATmega328P · SH1107 OLED · KY-040 · buzzer
```

Everything above the `KernelHal` line has no Arduino dependency. Details:
[docs/architecture.md](docs/architecture.md).

### Kernel

`kernel_begin()` initialises the scheduler and the app registry, registers
three **essential** tasks (input, app, display) and launches the launcher.
`main()` in `main.c` then adds two background tasks (heartbeat,
memwatch), and the main loop just calls `kernel_runOnce()`.

| Task      | Period     | Job                                                     |
|-----------|-----------:|---------------------------------------------------------|
| input     | 5 ms       | poll the encoder/button, route events to the app        |
| app       | per app    | call the foreground app's `onUpdate` (250 ms if none)   |
| display   | 10 ms      | draw a frame if one was requested                       |
| heartbeat | 500 ms     | blink D13 (background, suspendable)                     |
| memwatch  | 1000 ms    | sample SRAM figures (background, suspendable)           |

A long press is handled by the kernel itself: it calls the app's `onExit()`
and returns to the launcher.

### Scheduler

`runOnce()` wakes every WAITING task whose deadline has passed, then runs
**one** READY task, chosen round robin starting after the task that ran
last, and times it with `micros()`. Periodic tasks keep a fixed phase
(`next = deadline + period`). If a task fell more than a whole period
behind, the missed runs are skipped instead of replayed in a burst.

```
add → READY ⇄ RUNNING → WAITING → READY …      one-shot: RUNNING → TERMINATED
READY/WAITING/RUNNING → SUSPENDED → (resume) → WAITING/READY
```

Essential tasks cannot be suspended or terminated. A resumed periodic task
runs one period after the resume, and missed runs are not replayed. Full
state table, deadline rules and statistics precision:
[docs/scheduler.md](docs/scheduler.md).

### Why cooperative, not preemptive?

A preemptive kernel needs a separate stack for each task and locking around
shared data. On a chip with 2 KB of SRAM, where U8g2, the kernel and
the apps use 848 bytes, per-task stacks do not fit. Cooperative
tasks share one stack, cannot interrupt each other, and give a deterministic
schedule that can be unit-tested.

The trade-offs: a task must return quickly (no `delay()`); one stuck task
stops the whole system; and response time is bounded by the longest task,
which here is drawing a display frame over I2C. The encoder is
interrupt-driven, so turns made during a frame are counted, not lost.

### Application lifecycle

```
launch(app) → [previous app's onExit] → onInit (first time only) → onStart
foreground:   onInput(ev) per event · onUpdate(now) every updatePeriodMs · onRender() when redraw requested
leave:        onExit
```

App state survives in the background (the calculator keeps its numbers).
Background apps get no CPU time. The clock and stopwatch keep exact time
anyway because they are computed from `millis()` timestamps. `onRender` is
called once per display page (16 per frame) and must only draw.

## System Monitor

Open **6. System Monitor** from the menu. Rotate to change page, hold to
exit.

1. **Overview**: uptime, CPU estimate, registered/active tasks, worst scheduler
   overhead, and every task with its state letter
   (R ready, X running, W waiting, S suspended, T terminated) and run count.
2. **Memory**: total, static, heap, free-now (~), stack peak (~), never-used (~).
3. **One page per task**: id, state, period, runs, last/max execution time (µs),
   worst lateness (ms). **Press** to suspend or resume the task. Essential
   tasks (input, app, display) show *Essential (locked)* and refuse.
   Suspending *heartbeat* stops the LED; resuming restarts it.

## Memory constraints

| Build                         | Flash            | Static SRAM | Free for stack |
|-------------------------------|-----------------:|------------:|---------------:|
| Original sketch               | 22096 B (68%)    | 1383 B      | 665 B          |
| **Mini-OS kernel (default)**  | **27024 B (84%)**| **848 B**  | **1200 B**      |
| Without System Monitor        | 23926 B (74%)    | 841 B      | 1207 B          |

Measured with avr-gcc 7.3.0 and U8g2 2.35.30; full table in
[docs/benchmarks.md](docs/benchmarks.md). Rules followed throughout: no
heap allocation, no `String`, all constant text in flash, fixed-size
tables, U8g2 in page mode (a 2 KB frame buffer cannot fit).

Runtime SRAM figures on the Memory page are labelled `~` because they are
estimates. *Static* is exact (link-time .data + .bss). *Free now* is the
heap-to-stack gap when it was sampled. *Stack peak* comes from painting free
RAM with a pattern before `main()` and scanning for the deepest overwrite.
It is a lower bound, not an exact peak. See `sketch/src/drivers/sysmem.h`.

Compile-time switches: `MINIOS_ENABLE_SYSMON` and `MINIOS_ENABLE_HEARTBEAT`
in `sketch/src/config.h` (both on by default), and `MINIOS_TASK_CAPACITY`
in `sketch/src/kernel/task.h` (default 8 tasks).

## Building

Use GNU Make in a POSIX shell with a host C11 compiler. Firmware builds
also need avr-gcc, avr-libc, AVR binutils, curl, sha256sum, unzip and awk.
The first build downloads U8g2 2.35.30, checks its SHA-256 digest and
extracts only its C library. The firmware runs directly on the ATmega328P.

~~~sh
make test
make test SANITIZE=1  # requires AddressSanitizer and UBSan
make firmware
make firmware OUT=build/no-sysmon CPPFLAGS=-DMINIOS_ENABLE_SYSMON=0
make wokwi
~~~

To upload to an Uno with avrdude, substitute the board's serial port.

~~~sh
avrdude -p m328p -c arduino -P COM3 -b 115200 -D -U flash:w:build/firmware/minios.hex:i
~~~

For the Wokwi VS Code extension, open the repository after building and
run **Wokwi: Start Simulator**. The portable directory in `build/wokwi/`
includes the wiring, configuration and compiled firmware.

CI runs the host tests with and without sanitizers and builds both firmware
variants. See [manual checks](docs/manual-testing.md) for device tests.

## Adding an application

1. Create `sketch/src/apps/hello/hello.c`:
   ```c
   #include "../../drivers/display.h"
   #include "../../kernel/kernel.h"
   #include "../apps.h"

   static int count = 0;

   static void onInput(InputEvent ev) { count += inputStep(ev); }

   static void onRender(void) {
     display_header(PSTR("HELLO"));
     char text[12];
     snprintf_P(text, sizeof(text), PSTR("%d"), count);
     u8g2_DrawStr(&u8g2, 2, 40, text);
   }

   static const char NAME[] OS_FLASH = "Hello";
   const AppDescriptor APP_HELLO OS_FLASH = {
       NAME, NULL, NULL, NULL, onInput, onRender, NULL, 0, APP_FLAG_NONE,
   };
   ```
2. Declare it in `sketch/src/apps/apps.h`: `extern const AppDescriptor APP_HELLO;`
3. Add `&APP_HELLO,` to `APP_TABLE` in `sketch/src/apps/registry.c`.

It appears in the launcher automatically. Put logic you want to unit-test in a
`hello_logic.h` with no Arduino includes, as the other apps do. Watch the
flash budget (84% used by default).

## Known limitations

* **Cooperative only.** No preemption, no priorities. A frame draw (I2C
  transfer of the whole 128×128 screen) blocks every other task for its
  duration.
* **Runtime figures not yet measured.** Frame time, scheduler overhead and
  latency are measured by the firmware but have not been recorded on
  hardware or Wokwi yet (see [docs/benchmarks.md](docs/benchmarks.md)).
* Statistics: `totalUs` wraps after ~71.6 min of a task's CPU time;
  durations have 4 µs resolution; the CPU figure is an estimate.
* Stale-task-id detection wraps after 16 reuses of the same slot.
* The stack-peak figure is a lower bound.
* Flash is at 84%; the System Monitor can be compiled out to make room.
Deferred by design: virtual file system, UI redesign, preemptive scheduling,
other microcontrollers.

## Repository layout

```
sketch/main.c                entry point: HAL table, background tasks, the main loop
sketch/src/config.h          pins, constants, feature switches
sketch/src/kernel/           kernel, scheduler, task.h, timing.h, platform.h
sketch/src/framework/        app.h, app_manager
sketch/src/drivers/          display, input, sysmem
sketch/src/apps/             registry + one folder per app
tests/                       host unit tests
docs/                        architecture, scheduler, benchmarks, manual tests
diagram.json, wokwi.toml     Wokwi simulation
```
