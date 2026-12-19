// Mini-OS for Arduino Uno: entry point.
//
// Board wiring and application code live in src/ (the Arduino build compiles
// src/ recursively). This file only connects the hardware drivers to the
// kernel, registers the board's background tasks and runs the main loop.
#include <Arduino.h>

#include "src/apps/apps.h"
#include "src/config.h"
#include "src/drivers/display.h"
#include "src/drivers/input.h"
#include "src/drivers/sysmem.h"
#include "src/kernel/kernel.h"

// The kernel reaches the hardware only through this table.
static const KernelHal HAL = {
    millis,         // uint32_t millis()
    micros,         // uint32_t micros()
    input_poll,     // InputEvent pollInput()
    display_frame,  // void drawFrame(void (*draw)())
};

// ---- Background tasks (not essential: can be suspended in the monitor) ----

#if MINIOS_ENABLE_HEARTBEAT
// Blinks the on-board "L" LED (D13). A visible sign that the scheduler is
// alive; suspending it in the task manager stops the blinking.
static void heartbeatTask() {
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
}
static const char NAME_HEARTBEAT[] PROGMEM = "heartbeat";
#endif

// Samples SRAM figures for the System Monitor (the stack scan is too slow
// to repeat on every display page).
static void memwatchTask() {
  sysmem_sample();
}
static const char NAME_MEMWATCH[] PROGMEM = "memwatch";

static void halt(const __FlashStringHelper* reason) {
  u8g2.firstPage();
  do {
    display_header(F("MINI OS PANIC"));
    display_text(0, 30, reason);
  } while (u8g2.nextPage());
  for (;;) {
  }
}

void setup() {
  input_begin();
  display_begin();

  if (!kernel::begin(HAL, APP_TABLE, APP_COUNT)) halt(F("kernel init failed"));

  Scheduler& sched = kernel::scheduler();
#if MINIOS_ENABLE_HEARTBEAT
  pinMode(LED_BUILTIN, OUTPUT);
  if (sched.addPeriodic(NAME_HEARTBEAT, heartbeatTask, HEARTBEAT_PERIOD_MS) == INVALID_TASK)
    halt(F("task table full"));
#endif
  if (sched.addPeriodic(NAME_MEMWATCH, memwatchTask, MEMWATCH_PERIOD_MS) == INVALID_TASK)
    halt(F("task table full"));
}

void loop() {
  kernel::runOnce();
}
