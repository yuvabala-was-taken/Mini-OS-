#include <stdint.h>
#include <string.h>

#include "framework/app_manager.h"
#include "test_harness.h"

// Every callback appends a short token to this log, so tests can assert the
// exact lifecycle order, e.g. "A.init A.start A.exit B.init B.start".
static char lifecycle[512];

static void logEvent(const char* token) {
  if (lifecycle[0]) strncat(lifecycle, " ", sizeof(lifecycle) - strlen(lifecycle) - 1);
  strncat(lifecycle, token, sizeof(lifecycle) - strlen(lifecycle) - 1);
}

static InputEvent lastInputA = INPUT_NONE;
static InputEvent lastInputB = INPUT_NONE;
static uint32_t lastUpdateNow = 0;

static void aInit() { logEvent("A.init"); }
static void aStart() { logEvent("A.start"); }
static void aUpdate(uint32_t now) { lastUpdateNow = now; logEvent("A.update"); }
static void aInput(InputEvent ev) { lastInputA = ev; logEvent("A.input"); }
static void aRender() { logEvent("A.render"); }
static void aExit() { logEvent("A.exit"); }

static void bInit() { logEvent("B.init"); }
static void bStart() { logEvent("B.start"); }
static void bInput(InputEvent ev) { lastInputB = ev; logEvent("B.input"); }
static void bRender() { logEvent("B.render"); }
static void bExit() { logEvent("B.exit"); }

// C has only the mandatory onRender: all other callbacks are null.
static void cRender() { logEvent("C.render"); }

static const AppDescriptor APP_A = {"Alpha", aInit, aStart, aUpdate, aInput, aRender, aExit, 50, APP_FLAG_HIDDEN};
static const AppDescriptor APP_B = {"Beta", bInit, bStart, nullptr, bInput, bRender, bExit, 0, APP_FLAG_NONE};
static const AppDescriptor APP_C = {"Gamma", nullptr, nullptr, nullptr, nullptr, cRender, nullptr, 0, APP_FLAG_NONE};
static const AppDescriptor* const TABLE[] = {&APP_A, &APP_B, &APP_C};

static uint8_t hookApp = 0xEE;
static uint16_t hookPeriod = 0xEEEE;
static int hookCalls = 0;
static void switchHook(uint8_t app, uint16_t period) {
  hookApp = app;
  hookPeriod = period;
  hookCalls++;
}

static AppManager mgr;

static void fresh() {
  lifecycle[0] = '\0';
  lastInputA = lastInputB = INPUT_NONE;
  hookCalls = 0;
  hookApp = 0xEE;
  CHECK(mgr.begin(TABLE, 3, switchHook));
}

static bool logIs(const char* expected) {
  if (strcmp(lifecycle, expected) != 0) {
    printf("    lifecycle was: \"%s\"\n    expected:      \"%s\"\n", lifecycle, expected);
    return false;
  }
  return true;
}

// ------------------------------------------------------------ registration

TEST(app_registry_basics) {
  fresh();
  CHECK_EQ(3, mgr.count());
  CHECK_EQ(AppManager::NO_APP, mgr.current());
  CHECK(strcmp("Beta", mgr.name(1)) == 0);
  CHECK(mgr.isHidden(0));
  CHECK(!mgr.isHidden(1));
  AppDescriptor d;
  CHECK(mgr.descriptor(0, d));
  CHECK_EQ(50, d.updatePeriodMs);
}

TEST(app_registry_rejects_bad_tables) {
  AppManager m;
  CHECK(!m.begin(nullptr, 3));
  CHECK(!m.begin(TABLE, 0));
  CHECK(!m.begin(TABLE, AppManager::MAX_APPS + 1));
  CHECK_EQ(0, m.count());
}

TEST(app_invalid_ids) {
  fresh();
  CHECK(!mgr.isValid(3));
  CHECK(!mgr.isValid(AppManager::NO_APP));
  CHECK(!mgr.launch(3));
  CHECK(!mgr.launch(200));
  CHECK_EQ(AppManager::NO_APP, mgr.current());
  CHECK(mgr.name(7) == nullptr);
  AppDescriptor d;
  CHECK(!mgr.descriptor(9, d));
  CHECK(logIs(""));
  CHECK_EQ(0, hookCalls);
}

TEST(app_invalid_launch_keeps_current_app) {
  fresh();
  mgr.launch(1);
  lifecycle[0] = '\0';
  CHECK(!mgr.launch(42));
  CHECK_EQ(1, mgr.current());
  CHECK(logIs(""));
}

// --------------------------------------------------------------- lifecycle

TEST(app_lifecycle_first_launch) {
  fresh();
  CHECK(mgr.launch(0));
  CHECK(logIs("A.init A.start"));
  CHECK_EQ(0, mgr.current());
  CHECK(mgr.renderPending());
}

TEST(app_lifecycle_switch_order) {
  fresh();
  mgr.launch(0);
  mgr.launch(1);
  mgr.launch(0);
  mgr.launch(1);
  // onInit runs only on the first launch; onExit always precedes the next start.
  CHECK(logIs("A.init A.start A.exit B.init B.start B.exit A.start A.exit B.start"));
}

TEST(app_relaunching_current_app_is_noop) {
  fresh();
  mgr.launch(1);
  lifecycle[0] = '\0';
  CHECK(mgr.launch(1));
  CHECK(logIs(""));
  CHECK_EQ(1, hookCalls);
}

TEST(app_null_callbacks_are_allowed) {
  fresh();
  mgr.launch(2);  // C has no init/start
  mgr.dispatchInput(INPUT_SELECT);
  mgr.update(5);
  mgr.render();
  mgr.launch(1);  // C has no exit
  CHECK(logIs("C.render B.init B.start"));
}

TEST(app_switch_hook_receives_update_period) {
  fresh();
  mgr.launch(0);
  CHECK_EQ(0, hookApp);
  CHECK_EQ(50, hookPeriod);
  mgr.launch(1);
  CHECK_EQ(1, hookApp);
  CHECK_EQ(0, hookPeriod);
  CHECK_EQ(2, hookCalls);
}

// ---------------------------------------------------------- input dispatch

TEST(app_input_goes_to_foreground_only) {
  fresh();
  mgr.launch(0);
  mgr.dispatchInput(INPUT_RIGHT);
  CHECK_EQ(INPUT_RIGHT, lastInputA);
  CHECK_EQ(INPUT_NONE, lastInputB);
  mgr.launch(1);
  mgr.dispatchInput(INPUT_SELECT);
  CHECK_EQ(INPUT_SELECT, lastInputB);
  CHECK_EQ(INPUT_RIGHT, lastInputA);
}

TEST(app_input_none_is_not_dispatched) {
  fresh();
  mgr.launch(0);
  lifecycle[0] = '\0';
  mgr.clearRenderRequest();
  mgr.dispatchInput(INPUT_NONE);
  CHECK(logIs(""));
  CHECK(!mgr.renderPending());
}

TEST(app_input_before_any_launch_is_ignored) {
  fresh();
  mgr.dispatchInput(INPUT_SELECT);
  mgr.update(1);
  mgr.render();
  CHECK(logIs(""));
}

TEST(app_input_requests_render) {
  fresh();
  mgr.launch(1);
  mgr.clearRenderRequest();
  mgr.dispatchInput(INPUT_LEFT);
  CHECK(mgr.renderPending());
}

TEST(app_update_and_render_go_to_foreground) {
  fresh();
  mgr.launch(0);
  lifecycle[0] = '\0';
  mgr.update(1234);
  mgr.render();
  CHECK(logIs("A.update A.render"));
  CHECK_EQ(1234u, lastUpdateNow);
}

TEST(app_input_step_helper) {
  CHECK_EQ(1, inputStep(INPUT_RIGHT));
  CHECK_EQ(-1, inputStep(INPUT_LEFT));
  CHECK_EQ(0, inputStep(INPUT_SELECT));
  CHECK_EQ(0, inputStep(INPUT_NONE));
}
