// Clock: SELECT toggles set mode; in set mode, rotate to adjust by minutes.
// The time is derived from millis(), so it keeps running in the background.
#include "board.h"

#include "../../drivers/display.h"
#include "../../kernel/kernel.h"
#include "../apps.h"
#include "clock_logic.h"

static uint32_t clockBaseMillis = 0;
static int32_t clockOffsetSeconds = 0;
static bool clockSetMode = false;
static uint32_t shownSecond = 0;

static void onInit(void) {
  clockBaseMillis = millis();
  clockOffsetSeconds = 0;
  clockSetMode = false;
}

static void onStart(void) {
  shownSecond = clock_secondOfDay(clockOffsetSeconds, clockBaseMillis, millis());
}

// Redraw only when the displayed second changes (instead of every loop).
static void onUpdate(uint32_t now) {
  uint32_t second = clock_secondOfDay(clockOffsetSeconds, clockBaseMillis, now);
  if (second != shownSecond) {
    shownSecond = second;
    kernel_requestRender();
  }
}

static void onInput(InputEvent ev) {
  if (ev == INPUT_SELECT) clockSetMode = !clockSetMode;
  int8_t step = inputStep(ev);
  if (step != 0 && clockSetMode) clockOffsetSeconds = clock_adjust(clockOffsetSeconds, step);
  shownSecond = clock_secondOfDay(clockOffsetSeconds, clockBaseMillis, millis());
}

static void onRender(void) {
  // Draws the cached second: onRender runs once per display page, and
  // re-reading millis() here could show two different times in one frame.
  ClockTime t = clock_split(shownSecond);
  char timeText[10];
  snprintf_P(timeText, sizeof(timeText), PSTR("%02u:%02u:%02u"), t.h, t.m, t.s);

  display_header(PSTR("CLOCK"));
  u8g2_SetFont(&u8g2, u8g2_font_ncenB18_tr);
  u8g2_DrawStr(&u8g2, 12, 38, timeText);
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
  if (clockSetMode) {
    display_text(2, 58, PSTR("SET MODE"));
    display_text(2, 70, PSTR("Rotate: +/- 1 min"));
    display_text(2, 82, PSTR("SELECT: finish"));
  } else {
    display_text(2, 58, PSTR("SELECT: set"));
    display_text(2, 70, PSTR("Hold: BACK"));
  }
}

static const char NAME[] OS_FLASH = "Clock";

const AppDescriptor APP_CLOCK OS_FLASH = {
    NAME, onInit, onStart, onUpdate, onInput, onRender, NULL, 100, APP_FLAG_NONE,
};
