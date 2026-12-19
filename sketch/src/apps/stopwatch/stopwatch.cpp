// Stopwatch: SELECT starts/pauses; rotating while paused resets to zero.
// Elapsed time is computed from millis() timestamps, so it keeps counting
// while another app is in the foreground, without any background task.
#include <Arduino.h>

#include "../../drivers/display.h"
#include "../../kernel/kernel.h"
#include "../apps.h"
#include "stopwatch_logic.h"

static Stopwatch sw;
static uint32_t shownElapsed = 0;  // snapshot drawn by onRender

static void snapshot() {
  shownElapsed = stopwatch_elapsed(sw, millis());
}

static void onInit() {
  stopwatch_reset(sw, millis());
}

static void onStart() {
  snapshot();
}

// While running, redraw every update (20 per second) to animate the
// hundredths; while paused nothing changes, so nothing is redrawn.
static void onUpdate(uint32_t now) {
  if (!sw.running) return;
  shownElapsed = stopwatch_elapsed(sw, now);
  kernel::requestRender();
}

static void onInput(InputEvent ev) {
  uint32_t now = millis();
  if (ev == INPUT_SELECT) stopwatch_toggle(sw, now);
  else if (inputStep(ev) != 0 && !sw.running) stopwatch_reset(sw, now);
  snapshot();
}

static void onRender() {
  StopwatchFields f = stopwatch_fields(shownElapsed);
  char timeText[16];
  snprintf_P(timeText, sizeof(timeText), PSTR("%02u:%02u.%02u"), f.minutes, f.seconds, f.centis);

  display_header(F("STOPWATCH"));
  u8g2.setFont(u8g2_font_ncenB18_tr);
  u8g2.drawStr(10, 40, timeText);
  u8g2.setFont(u8g2_font_6x10_tr);
  if (sw.running) display_text(2, 62, F("RUNNING"));
  else display_text(2, 62, F("PAUSED"));
  display_text(2, 76, F("SELECT: start/pause"));
  display_text(2, 88, F("Rotate when paused: reset"));
  display_text(2, 100, F("Hold: BACK"));
}

static const char NAME[] OS_FLASH = "Stopwatch";

const AppDescriptor APP_STOPWATCH OS_FLASH = {
    NAME, onInit, onStart, onUpdate, onInput, onRender, nullptr, 50, APP_FLAG_NONE,
};
