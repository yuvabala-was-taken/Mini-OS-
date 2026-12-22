#include "kernel.h"

#include "platform.h"
#include "timing.h"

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
    if (manager_current(&apps_) != LAUNCHER_APP) manager_launch(&apps_, LAUNCHER_APP);
    return;
  }
  manager_dispatchInput(&apps_, ev);
}

static void inputTaskFn(void) {
  for (uint8_t i = 0; i < MAX_EVENTS_PER_POLL; i++) {
    InputEvent ev = hal_.pollInput();
    if (ev == INPUT_NONE) break;
    handleEvent(ev);
  }
}

static void appTaskFn(void) {
  manager_update(&apps_, hal_.millis());
}

static void renderCurrentPage(void) {
  manager_render(&apps_);
}

static void displayTaskFn(void) {
  if (!manager_renderPending(&apps_)) return;
  manager_clearRenderRequest(&apps_);
  hal_.drawFrame(renderCurrentPage);
  frames_++;
}

// Called by AppManager after every switch.
static void onAppSwitch(uint8_t id, uint16_t updatePeriodMs) {
  (void)id;
  uint16_t period = updatePeriodMs ? updatePeriodMs : IDLE_APP_PERIOD_MS;
  scheduler_setPeriod(&scheduler_, appTask_, period);
  scheduler_delay(&scheduler_, appTask_, 0);  // first onUpdate on the next pass
}

// --------------------------------------------------------------- public API

bool kernel_begin(KernelHal hal, const AppDescriptor* const* apps, uint8_t appCount) {
  if (!hal.millis || !hal.micros || !hal.pollInput || !hal.drawFrame) return false;
  hal_ = hal;
  bootMs_ = hal_.millis();
  frames_ = 0;

  scheduler_begin(&scheduler_, hal_.millis, hal_.micros);
  inputTask_ = scheduler_addPeriodic(&scheduler_, NAME_INPUT, inputTaskFn, INPUT_PERIOD_MS, TASK_FLAG_ESSENTIAL, 0);
  appTask_ = scheduler_addPeriodic(&scheduler_, NAME_APP, appTaskFn, IDLE_APP_PERIOD_MS, TASK_FLAG_ESSENTIAL, 0);
  displayTask_ =
      scheduler_addPeriodic(&scheduler_, NAME_DISPLAY, displayTaskFn, DISPLAY_PERIOD_MS, TASK_FLAG_ESSENTIAL, 0);
  if (inputTask_ == INVALID_TASK || appTask_ == INVALID_TASK || displayTask_ == INVALID_TASK)
    return false;

  if (!manager_begin(&apps_, apps, appCount, onAppSwitch)) return false;
  return manager_launch(&apps_, LAUNCHER_APP);
}

void kernel_runOnce(void) {
  scheduler_runOnce(&scheduler_);
}

Scheduler* kernel_scheduler(void) {
  return &scheduler_;
}

AppManager* kernel_apps(void) {
  return &apps_;
}

bool kernel_launch(uint8_t appId) {
  return manager_launch(&apps_, appId);
}

void kernel_requestRender(void) {
  manager_requestRender(&apps_);
}

uint32_t kernel_uptimeMs(void) {
  return timing_elapsed(hal_.millis(), bootMs_);
}

uint32_t kernel_frameCount(void) {
  return frames_;
}

TaskId kernel_inputTask(void) {
  return inputTask_;
}

TaskId kernel_appTask(void) {
  return appTask_;
}

TaskId kernel_displayTask(void) {
  return displayTask_;
}
