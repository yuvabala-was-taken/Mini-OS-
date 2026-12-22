// Mini-OS kernel.
//
// Responsibilities:
//   * initialise the scheduler and the application framework
//   * register the essential system tasks (input, app update, display)
//   * distribute input events (global BACK = return to the launcher)
//   * coordinate application switches with the scheduler
//   * run the main loop: one scheduler pass per kernel_runOnce()
//
// The kernel has no Arduino dependency. All hardware access goes through the
// KernelHal function table filled in by the sketch, so the kernel can run in
// unit tests with simulated time and scripted input.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "../framework/app.h"
#include "../framework/app_manager.h"
#include "scheduler.h"

typedef struct {
  uint32_t (*millis)(void);
  uint32_t (*micros)(void);
  // Returns the next pending input event, or INPUT_NONE.
  InputEvent (*pollInput)(void);
  // Draws one full frame by calling draw() once per display page.
  void (*drawFrame)(void (*draw)(void));
} KernelHal;

#define LAUNCHER_APP (0)  // index 0 of the app table

#define INPUT_PERIOD_MS (5)
#define DISPLAY_PERIOD_MS (10)
// Period of the app-update task when the foreground app has no onUpdate.
#define IDLE_APP_PERIOD_MS (250)
// At most this many queued input events are handled per input-task run.
#define MAX_EVENTS_PER_POLL (4)

// Returns false if the HAL is incomplete, the app table is invalid or the
// system tasks do not fit in the task table.
bool kernel_begin(KernelHal hal, const AppDescriptor* const* apps, uint8_t appCount);

// One scheduler pass. Call from the main loop.
void kernel_runOnce(void);

Scheduler* kernel_scheduler(void);
AppManager* kernel_apps(void);

// Services for applications.
bool kernel_launch(uint8_t appId);
void kernel_requestRender(void);
uint32_t kernel_uptimeMs(void);
uint32_t kernel_frameCount(void);  // frames drawn since boot

TaskId kernel_inputTask(void);
TaskId kernel_appTask(void);
TaskId kernel_displayTask(void);
