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

static void aInit(void) { logEvent("A.init"); }
static void aStart(void) { logEvent("A.start"); }
static void aUpdate(uint32_t now) { lastUpdateNow = now; logEvent("A.update"); }
static void aInput(InputEvent ev) { lastInputA = ev; logEvent("A.input"); }
static void aRender(void) { logEvent("A.render"); }
static void aExit(void) { logEvent("A.exit"); }

static void bInit(void) { logEvent("B.init"); }
static void bStart(void) { logEvent("B.start"); }
static void bInput(InputEvent ev) { lastInputB = ev; logEvent("B.input"); }
static void bRender(void) { logEvent("B.render"); }
static void bExit(void) { logEvent("B.exit"); }

// C has only the mandatory onRender: all other callbacks are null.
static void cRender(void) { logEvent("C.render"); }

static const AppDescriptor APP_A = {"Alpha", aInit, aStart, aUpdate, aInput, aRender, aExit, 50, APP_FLAG_HIDDEN};
static const AppDescriptor APP_B = {"Beta", bInit, bStart, NULL, bInput, bRender, bExit, 0, APP_FLAG_NONE};
static const AppDescriptor APP_C = {"Gamma", NULL, NULL, NULL, NULL, cRender, NULL, 0, APP_FLAG_NONE};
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

static void fresh(void) {
  lifecycle[0] = '\0';
  lastInputA = lastInputB = INPUT_NONE;
  hookCalls = 0;
  hookApp = 0xEE;
  CHECK(manager_begin(&mgr, TABLE, 3, switchHook));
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
  CHECK_EQ(3, manager_count(&mgr));
  CHECK_EQ(NO_APP, manager_current(&mgr));
  CHECK(strcmp("Beta", manager_name(&mgr, 1)) == 0);
  CHECK(manager_isHidden(&mgr, 0));
  CHECK(!manager_isHidden(&mgr, 1));
  AppDescriptor d;
  CHECK(manager_descriptor(&mgr, 0, &d));
  CHECK_EQ(50, d.updatePeriodMs);
}

TEST(app_registry_rejects_bad_tables) {
  AppManager m;
  CHECK(!manager_begin(&m, NULL, 3, NULL));
  CHECK(!manager_begin(&m, TABLE, 0, NULL));
  CHECK(!manager_begin(&m, TABLE, MAX_APPS + 1, NULL));
  CHECK_EQ(0, manager_count(&m));
}

TEST(app_invalid_ids) {
  fresh();
  CHECK(!manager_isValid(&mgr, 3));
  CHECK(!manager_isValid(&mgr, NO_APP));
  CHECK(!manager_launch(&mgr, 3));
  CHECK(!manager_launch(&mgr, 200));
  CHECK_EQ(NO_APP, manager_current(&mgr));
  CHECK(manager_name(&mgr, 7) == NULL);
  AppDescriptor d;
  CHECK(!manager_descriptor(&mgr, 9, &d));
  CHECK(logIs(""));
  CHECK_EQ(0, hookCalls);
}

TEST(app_invalid_launch_keeps_current_app) {
  fresh();
  manager_launch(&mgr, 1);
  lifecycle[0] = '\0';
  CHECK(!manager_launch(&mgr, 42));
  CHECK_EQ(1, manager_current(&mgr));
  CHECK(logIs(""));
}

// --------------------------------------------------------------- lifecycle

TEST(app_lifecycle_first_launch) {
  fresh();
  CHECK(manager_launch(&mgr, 0));
  CHECK(logIs("A.init A.start"));
  CHECK_EQ(0, manager_current(&mgr));
  CHECK(manager_renderPending(&mgr));
}

TEST(app_lifecycle_switch_order) {
  fresh();
  manager_launch(&mgr, 0);
  manager_launch(&mgr, 1);
  manager_launch(&mgr, 0);
  manager_launch(&mgr, 1);
  // onInit runs only on the first launch; onExit always precedes the next start.
  CHECK(logIs("A.init A.start A.exit B.init B.start B.exit A.start A.exit B.start"));
}

TEST(app_relaunching_current_app_is_noop) {
  fresh();
  manager_launch(&mgr, 1);
  lifecycle[0] = '\0';
  CHECK(manager_launch(&mgr, 1));
  CHECK(logIs(""));
  CHECK_EQ(1, hookCalls);
}

TEST(app_null_callbacks_are_allowed) {
  fresh();
  manager_launch(&mgr, 2);  // C has no init/start
  manager_dispatchInput(&mgr, INPUT_SELECT);
  manager_update(&mgr, 5);
  manager_render(&mgr);
  manager_launch(&mgr, 1);  // C has no exit
  CHECK(logIs("C.render B.init B.start"));
}

TEST(app_switch_hook_receives_update_period) {
  fresh();
  manager_launch(&mgr, 0);
  CHECK_EQ(0, hookApp);
  CHECK_EQ(50, hookPeriod);
  manager_launch(&mgr, 1);
  CHECK_EQ(1, hookApp);
  CHECK_EQ(0, hookPeriod);
  CHECK_EQ(2, hookCalls);
}

// ---------------------------------------------------------- input dispatch

TEST(app_input_goes_to_foreground_only) {
  fresh();
  manager_launch(&mgr, 0);
  manager_dispatchInput(&mgr, INPUT_RIGHT);
  CHECK_EQ(INPUT_RIGHT, lastInputA);
  CHECK_EQ(INPUT_NONE, lastInputB);
  manager_launch(&mgr, 1);
  manager_dispatchInput(&mgr, INPUT_SELECT);
  CHECK_EQ(INPUT_SELECT, lastInputB);
  CHECK_EQ(INPUT_RIGHT, lastInputA);
}

TEST(app_input_none_is_not_dispatched) {
  fresh();
  manager_launch(&mgr, 0);
  lifecycle[0] = '\0';
  manager_clearRenderRequest(&mgr);
  manager_dispatchInput(&mgr, INPUT_NONE);
  CHECK(logIs(""));
  CHECK(!manager_renderPending(&mgr));
}

TEST(app_input_before_any_launch_is_ignored) {
  fresh();
  manager_dispatchInput(&mgr, INPUT_SELECT);
  manager_update(&mgr, 1);
  manager_render(&mgr);
  CHECK(logIs(""));
}

TEST(app_input_requests_render) {
  fresh();
  manager_launch(&mgr, 1);
  manager_clearRenderRequest(&mgr);
  manager_dispatchInput(&mgr, INPUT_LEFT);
  CHECK(manager_renderPending(&mgr));
}

TEST(app_update_and_render_go_to_foreground) {
  fresh();
  manager_launch(&mgr, 0);
  lifecycle[0] = '\0';
  manager_update(&mgr, 1234);
  manager_render(&mgr);
  CHECK(logIs("A.update A.render"));
  CHECK_EQ(1234u, lastUpdateNow);
}

TEST(app_input_step_helper) {
  CHECK_EQ(1, inputStep(INPUT_RIGHT));
  CHECK_EQ(-1, inputStep(INPUT_LEFT));
  CHECK_EQ(0, inputStep(INPUT_SELECT));
  CHECK_EQ(0, inputStep(INPUT_NONE));
}
