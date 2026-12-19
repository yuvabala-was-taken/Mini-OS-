#include "kernel.h"

#include "platform.h"
#include "timing.h"

namespace kernel {

static KernelHal hal_;
static Scheduler scheduler_;
static AppManager apps_;
static uint32_t bootMs_ = 0;
static uint32_t frames_ = 0;
static TaskId inputTask_ = INVALID_TASK;
static TaskId appTask_ = INVALID_TASK;
static TaskId displayTask_ = INVALID_TASK;

static const char NAME_INPUT[] OS_FLASH = "input";
static const char NAME_APP[] OS_FLASH = "app";
static const char NAME_DISPLAY[] OS_FLASH = "display";

// ------------------------------------------------------------ system tasks

static void handleEvent(InputEvent ev) {
  if (ev == INPUT_BACK) {
    // Long press always returns to the launcher; the app's onExit() runs
    // (Notes saves to EEPROM there). On the launcher itself it is ignored,
    // as in the original sketch.
    if (apps_.current() != LAUNCHER_APP) apps_.launch(LAUNCHER_APP);
    return;
  }
  apps_.dispatchInput(ev);
}

static void inputTaskFn() {
  for (uint8_t i = 0; i < MAX_EVENTS_PER_POLL; i++) {
    InputEvent ev = hal_.pollInput();
    if (ev == INPUT_NONE) break;
    handleEvent(ev);
  }
}

static void appTaskFn() {
  apps_.update(hal_.millis());
}

static void renderCurrentPage() {
  apps_.render();
}

static void displayTaskFn() {
  if (!apps_.renderPending()) return;
  apps_.clearRenderRequest();
  hal_.drawFrame(renderCurrentPage);
  frames_++;
}

// Called by AppManager after every switch.
static void onAppSwitch(uint8_t, uint16_t updatePeriodMs) {
  uint16_t period = updatePeriodMs ? updatePeriodMs : IDLE_APP_PERIOD_MS;
  scheduler_.setPeriod(appTask_, period);
  scheduler_.delay(appTask_, 0);  // first onUpdate on the next pass
}

// --------------------------------------------------------------- public API

bool begin(const KernelHal& hal, const AppDescriptor* const* apps, uint8_t appCount) {
  if (!hal.millis || !hal.micros || !hal.pollInput || !hal.drawFrame) return false;
  hal_ = hal;
  bootMs_ = hal_.millis();
  frames_ = 0;

  scheduler_.begin(hal_.millis, hal_.micros);
  inputTask_ = scheduler_.addPeriodic(NAME_INPUT, inputTaskFn, INPUT_PERIOD_MS, TASK_FLAG_ESSENTIAL);
  appTask_ = scheduler_.addPeriodic(NAME_APP, appTaskFn, IDLE_APP_PERIOD_MS, TASK_FLAG_ESSENTIAL);
  displayTask_ =
      scheduler_.addPeriodic(NAME_DISPLAY, displayTaskFn, DISPLAY_PERIOD_MS, TASK_FLAG_ESSENTIAL);
  if (inputTask_ == INVALID_TASK || appTask_ == INVALID_TASK || displayTask_ == INVALID_TASK)
    return false;

  if (!apps_.begin(apps, appCount, onAppSwitch)) return false;
  return apps_.launch(LAUNCHER_APP);
}

void runOnce() {
  scheduler_.runOnce();
}

Scheduler& scheduler() {
  return scheduler_;
}

AppManager& apps() {
  return apps_;
}

bool launch(uint8_t appId) {
  return apps_.launch(appId);
}

void requestRender() {
  apps_.requestRender();
}

uint32_t uptimeMs() {
  return timing::elapsed(hal_.millis(), bootMs_);
}

uint32_t frameCount() {
  return frames_;
}

TaskId inputTask() {
  return inputTask_;
}

TaskId appTask() {
  return appTask_;
}

TaskId displayTask() {
  return displayTask_;
}

}  // namespace kernel
