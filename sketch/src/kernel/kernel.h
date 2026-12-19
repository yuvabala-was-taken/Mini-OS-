// Mini-OS kernel.
//
// Responsibilities:
//   * initialise the scheduler and the application framework
//   * register the essential system tasks (input, app update, display)
//   * distribute input events (global BACK = return to the launcher)
//   * coordinate application switches with the scheduler
//   * run the main loop: one scheduler pass per kernel::runOnce()
//
// The kernel has no Arduino dependency. All hardware access goes through the
// KernelHal function table filled in by the sketch, so the kernel can run in
// unit tests with simulated time and scripted input.
#pragma once

#include <stdint.h>

#include "../framework/app.h"
#include "../framework/app_manager.h"
#include "scheduler.h"

struct KernelHal {
  uint32_t (*millis)();
  uint32_t (*micros)();
  // Returns the next pending input event, or INPUT_NONE.
  InputEvent (*pollInput)();
  // Draws one full frame by calling draw() once per display page.
  void (*drawFrame)(void (*draw)());
};

namespace kernel {

static const uint8_t LAUNCHER_APP = 0;  // index 0 of the app table

static const uint16_t INPUT_PERIOD_MS = 5;
static const uint16_t DISPLAY_PERIOD_MS = 10;
// Period of the app-update task when the foreground app has no onUpdate.
static const uint16_t IDLE_APP_PERIOD_MS = 250;
// At most this many queued input events are handled per input-task run.
static const uint8_t MAX_EVENTS_PER_POLL = 4;

// Returns false if the HAL is incomplete, the app table is invalid or the
// system tasks do not fit in the task table.
bool begin(const KernelHal& hal, const AppDescriptor* const* apps, uint8_t appCount);

// One scheduler pass. Call from loop().
void runOnce();

Scheduler& scheduler();
AppManager& apps();

// Services for applications.
bool launch(uint8_t appId);
void requestRender();
uint32_t uptimeMs();
uint32_t frameCount();  // frames drawn since boot

TaskId inputTask();
TaskId appTask();
TaskId displayTask();

}  // namespace kernel
