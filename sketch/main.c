// Mini-OS for Arduino Uno: entry point.
//
// Board wiring and application code live in src/. This file only connects the hardware drivers to the
// kernel, registers the board's background tasks and runs the main loop.
#include "board.h"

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
    display_frame,  // void drawFrame(void (*draw)(void))
};

// ---- Background tasks (not essential: can be suspended in the monitor) ----

#if MINIOS_ENABLE_HEARTBEAT
// Blinks the on-board "L" LED (D13). A visible sign that the scheduler is
// alive; suspending it in the task manager stops the blinking.
static void heartbeatTask(void) {
  PINB = _BV(PB5);
}
static const char NAME_HEARTBEAT[] PROGMEM = "heartbeat";
#endif

// Samples SRAM figures for the System Monitor (the stack scan is too slow
// to repeat on every display page).
static void memwatchTask(void) {
  sysmem_sample();
}
static const char NAME_MEMWATCH[] PROGMEM = "memwatch";

static void halt(const char* reason) {
  u8g2_FirstPage(&u8g2);
  do {
    display_header(PSTR("MINI OS PANIC"));
    display_text(0, 30, reason);
  } while (u8g2_NextPage(&u8g2));
  for (;;) {
  }
}

int main(void) {
  board_begin();
  input_begin();
  display_begin();

  if (!kernel_begin(HAL, APP_TABLE, APP_COUNT)) halt(PSTR("kernel init failed"));

  Scheduler* sched = kernel_scheduler();
#if MINIOS_ENABLE_HEARTBEAT
  DDRB |= _BV(PB5);
  if (scheduler_addPeriodic(sched, NAME_HEARTBEAT, heartbeatTask, HEARTBEAT_PERIOD_MS, TASK_FLAG_NONE, 0) == INVALID_TASK)
    halt(PSTR("task table full"));
#endif
  if (scheduler_addPeriodic(sched, NAME_MEMWATCH, memwatchTask, MEMWATCH_PERIOD_MS, TASK_FLAG_NONE, 0) == INVALID_TASK)
    halt(PSTR("task table full"));

  for (;;) kernel_runOnce();
}
