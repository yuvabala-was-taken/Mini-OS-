# Architecture

Mini-OS is layered so that everything above the drivers is plain C++ with
no Arduino dependency. That is what makes the kernel, scheduler and
application framework testable on a desktop computer.

```
 ┌───────────────────────────────────────────────────────────────────────┐
 │ Applications (src/apps)                                               │
 │  Launcher  Calculator  Clock  Stopwatch  Notes  Flappy  SystemMonitor │
 │  each = one AppDescriptor in flash + its own static state             │
 │  pure logic in *_logic.h (host-tested)                                │
 ├───────────────────────────────────────────────────────────────────────┤
 │ Application framework (src/framework)                                 │
 │  AppDescriptor: onInit/onStart/onUpdate/onInput/onRender/onExit       │
 │  AppManager: registry, foreground app, lifecycle, redraw requests     │
 ├───────────────────────────────────────────────────────────────────────┤
 │ Kernel (src/kernel)                          ── no Arduino headers ── │
 │  kernel     system tasks, event routing, app switching, main loop    │
 │  scheduler  cooperative round-robin, task table, statistics, CPU est. │
 │  task.h / timing.h / platform.h                                       │
 ├──────────────────────────── KernelHal ────────────────────────────────┤
 │ Drivers (src/drivers)                         ── Arduino / AVR only ─ │
 │  display (U8g2 SH1107, page mode)  input (KY-040 ISR + button)        │
 │  sysmem (SRAM figures, stack painting)                                │
 ├───────────────────────────────────────────────────────────────────────┤
 │ Hardware: ATmega328P, SH1107 128x128 OLED (I2C), KY-040, buzzer, D13  │
 └───────────────────────────────────────────────────────────────────────┘
```

`sketch/sketch.ino` is only glue: it fills the `KernelHal` table with the
driver functions, calls `kernel::begin()`, registers the board's background
tasks and calls `kernel::runOnce()` from `loop()`.

## The hardware boundary

```cpp
struct KernelHal {
  uint32_t (*millis)();
  uint32_t (*micros)();
  InputEvent (*pollInput)();           // next event or INPUT_NONE
  void (*drawFrame)(void (*draw)());   // run draw() once per display page
};
```

On the Uno these point at `millis`, `micros`, `input_poll` and
`display_frame`. In the tests they point at a simulated clock, a scripted
event queue and a fake 16-page display.

Applications do call the display driver (`u8g2`, `display_text`, …) from
`onRender`. Drawing is the one hardware access an app needs, and routing it
through another abstraction would cost flash for no benefit at this size.
App state, input handling and rendering are still separate callbacks, and
the computational parts of each app live in a `*_logic.h` header with no
hardware dependency.

## Tasks in the default firmware

| Task      | Period | Essential | Registered by | Purpose                              |
|-----------|-------:|:---------:|---------------|--------------------------------------|
| input     | 5 ms   | yes       | kernel        | poll encoder/button, route events    |
| app       | per app| yes       | kernel        | foreground app's `onUpdate`          |
| display   | 10 ms  | yes       | kernel        | draw a frame if one was requested    |
| heartbeat | 500 ms | no        | sketch        | blink the on-board LED (D13)         |
| memwatch  | 1000 ms| no        | sketch        | sample SRAM figures for the monitor  |

Six of the eight task slots are used (`MINIOS_TASK_CAPACITY`, max 15).

## Event flow

```
 encoder ISR ──counts──► input_poll() ──InputEvent──► input task
                                                     │
                     INPUT_BACK ─────────────────────┤──► AppManager.launch(launcher)
                                                     │       (onExit of current app)
                     LEFT / RIGHT / SELECT ──────────┴──► foreground onInput()
                                                             └─► render requested
 display task: if render requested ──► drawFrame(onRender) ×16 pages
```

`INPUT_BACK` (long press) is handled by the kernel for every app, so apps
no longer each check for "hold to exit". As in the original, a long press
on the launcher does nothing.

## Rendering

The SH1107 is driven in U8g2 page mode: one 128-byte page buffer instead of
a 2 KB frame buffer, which the Uno could not hold at all. U8g2 calls the
draw function once per 8-pixel-high page (16 times per frame). Consequences:

* `onRender` must be free of side effects and must draw the same picture on
  every call within a frame. Apps that show changing time take a snapshot
  in `onUpdate`/`onInput` and render the snapshot.
* A frame blocks the scheduler for its full duration (tens of
  milliseconds, dominated by the I2C transfer). This is the largest
  latency in the system; see [scheduler.md](scheduler.md).
* Frames are drawn only when something requested one (input, an app's
  `kernel::requestRender()`, an app switch), not on every loop pass as in
  the original sketch.

## Source layout

```
sketch/
  sketch.ino              glue: HAL table, background tasks, loop()
  src/config.h            pins, timing constants, feature switches
  src/kernel/             kernel.*, scheduler.*, task.h, timing.h, platform.h
  src/framework/          app.h, app_manager.*
  src/drivers/            display.*, input.*, sysmem.*
  src/apps/               apps.h, registry.cpp, one folder per app
tests/                    host unit tests + harness
tools/make_wokwi_bundle.py
docs/
```

The sketch lives in `sketch/` because the Arduino IDE and arduino-cli
require the folder name to match the `.ino` name. The original repository
had `sketch.ino` in a folder named `Mini-OS-`, which arduino-cli refuses
to open ("main file missing from sketch").
