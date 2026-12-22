// Integration tests: kernel + scheduler + app framework with a fake HAL.
#include <stdint.h>
#include <string.h>

#include "fake_clock.h"
#include "kernel/kernel.h"
#include "test_harness.h"

// ------------------------------------------------------------- fake HAL

static InputEvent queue[16];
static int qHead = 0, qTail = 0;
static void push(InputEvent ev) { queue[qTail++ % 16] = ev; }
static InputEvent fakePoll(void) { return qHead == qTail ? INPUT_NONE : queue[qHead++ % 16]; }

static int pagesDrawn = 0;
static void fakeDrawFrame(void (*draw)(void)) {
  for (int page = 0; page < 16; page++) {  // SH1107 128x128 has 16 pages
    draw();
    pagesDrawn++;
  }
}

static const KernelHal HAL = {millis, micros, fakePoll, fakeDrawFrame};

// ------------------------------------------------------------- fake apps

static int launcherInputs = 0, launcherRenders = 0;
static int appStarts = 0, appExits = 0, appUpdates = 0, appRenders = 0;
static InputEvent appLastInput = INPUT_NONE;

static void launcherInput(InputEvent ev) {
  launcherInputs++;
  if (ev == INPUT_SELECT) kernel_launch(1);
}
static void launcherRender(void) { launcherRenders++; }

static void appStart(void) { appStarts++; }
static void appExit(void) { appExits++; }
static void appUpdate(uint32_t now) { (void)now; appUpdates++; }
static void appInput(InputEvent ev) { appLastInput = ev; }
static void appRender(void) { appRenders++; }

static const AppDescriptor LAUNCHER = {"Launcher", NULL, NULL, NULL, launcherInput,
                                       launcherRender, NULL, 0, APP_FLAG_HIDDEN};
static const AppDescriptor TICKER = {"Ticker", NULL, appStart, appUpdate, appInput,
                                     appRender, appExit, 20, APP_FLAG_NONE};
static const AppDescriptor* const APPS[] = {&LAUNCHER, &TICKER};

static void boot(void) {
  setTime(5000);
  qHead = qTail = 0;
  pagesDrawn = 0;
  launcherInputs = launcherRenders = 0;
  appStarts = appExits = appUpdates = appRenders = 0;
  appLastInput = INPUT_NONE;
  CHECK(kernel_begin(HAL, APPS, 2));
}

// Simulates `ms` milliseconds of the main loop.
static void run(uint32_t ms) {
  for (uint32_t i = 0; i < ms; i++) {
    advanceMs(1);
    for (int pass = 0; pass < 8; pass++) kernel_runOnce();
  }
}

// ------------------------------------------------------------------ tests

TEST(kernel_rejects_incomplete_hal) {
  KernelHal bad = HAL;
  bad.drawFrame = NULL;
  CHECK(!kernel_begin(bad, APPS, 2));
}

TEST(kernel_rejects_empty_app_table) {
  setTime(0);
  CHECK(!kernel_begin(HAL, APPS, 0));
}

TEST(kernel_boots_into_launcher_and_draws_it) {
  boot();
  CHECK_EQ(LAUNCHER_APP, manager_current(kernel_apps()));
  CHECK_EQ(3, scheduler_registeredCount(kernel_scheduler()));
  run(20);
  CHECK_EQ(1u, kernel_frameCount());
  CHECK_EQ(16, launcherRenders);  // one call per display page
}

TEST(kernel_system_tasks_are_essential) {
  boot();
  Scheduler* s = kernel_scheduler();
  CHECK_EQ(SCHED_PROTECTED, scheduler_suspend(s, kernel_inputTask()));
  CHECK_EQ(SCHED_PROTECTED, scheduler_suspend(s, kernel_appTask()));
  CHECK_EQ(SCHED_PROTECTED, scheduler_suspend(s, kernel_displayTask()));
  CHECK_EQ(SCHED_PROTECTED, scheduler_terminate(s, kernel_displayTask()));
}

TEST(kernel_redraws_only_when_requested) {
  boot();
  run(50);
  uint32_t frames = kernel_frameCount();
  run(500);  // launcher has no onUpdate and nothing happens
  CHECK_EQ(frames, kernel_frameCount());
  kernel_requestRender();
  run(20);
  CHECK_EQ(frames + 1, kernel_frameCount());
}

TEST(kernel_input_reaches_foreground_app) {
  boot();
  push(INPUT_RIGHT);
  run(10);
  CHECK_EQ(1, launcherInputs);
}

TEST(kernel_launch_via_select_then_back) {
  boot();
  push(INPUT_SELECT);  // launcher launches app 1
  run(10);
  CHECK_EQ(1, manager_current(kernel_apps()));
  CHECK_EQ(1, appStarts);
  push(INPUT_LEFT);
  run(10);
  CHECK_EQ(INPUT_LEFT, appLastInput);
  push(INPUT_BACK);  // long press: global back
  run(10);
  CHECK_EQ(LAUNCHER_APP, manager_current(kernel_apps()));
  CHECK_EQ(1, appExits);
}

TEST(kernel_back_on_launcher_is_ignored) {
  boot();
  push(INPUT_BACK);
  run(10);
  CHECK_EQ(LAUNCHER_APP, manager_current(kernel_apps()));
  CHECK_EQ(0, launcherInputs);  // BACK is never forwarded to apps
}

TEST(kernel_back_is_not_forwarded_to_app) {
  boot();
  kernel_launch(1);
  push(INPUT_BACK);
  run(10);
  CHECK_EQ(INPUT_NONE, appLastInput);
}

TEST(kernel_app_updates_follow_app_period) {
  boot();
  kernel_launch(1);  // update period 20 ms
  run(200);
  // First update right after the switch, then every 20 ms.
  CHECK(appUpdates >= 10 && appUpdates <= 11);
}

TEST(kernel_background_app_gets_no_updates) {
  boot();
  kernel_launch(1);
  run(100);
  kernel_launch(LAUNCHER_APP);
  int before = appUpdates;
  run(500);
  CHECK_EQ(before, appUpdates);
}

TEST(kernel_handles_burst_of_events) {
  boot();
  kernel_launch(1);
  for (int i = 0; i < 6; i++) push(INPUT_RIGHT);
  push(INPUT_SELECT);
  run(20);
  CHECK_EQ(INPUT_SELECT, appLastInput);  // all queued events delivered in order
}

TEST(kernel_uptime) {
  boot();
  run(1234);
  CHECK_EQ(1234u, kernel_uptimeMs());
}

TEST(kernel_uptime_across_millis_rollover) {
  qHead = qTail = 0;
  setTime(UINT32_MAX - 99u);
  CHECK(kernel_begin(HAL, APPS, 2));
  run(300);
  CHECK_EQ(300u, kernel_uptimeMs());
}
