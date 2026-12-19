#include "../apps.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

static unsigned long clockBaseMillis = 0;
static long clockOffsetSeconds = 0;
static bool clockSetMode = false;

void clockEnter() {
  clockBaseMillis = millis();
  clockOffsetSeconds = 0;
  clockSetMode = false;
}

void runClock() {
  int step = input_readEncoderStep();

  if (selectEvent) {
    selectEvent = false;
    clockSetMode = !clockSetMode;
  }

  if (step != 0 && clockSetMode) clockOffsetSeconds += step * 60L;

  if (backEvent) {
    exitToMenu();
    return;
  }

  long totalSeconds = clockOffsetSeconds + (millis() - clockBaseMillis) / 1000UL;
  int h = (totalSeconds / 3600) % 24;
  int m = (totalSeconds / 60) % 60;
  int s = totalSeconds % 60;

  char timeText[10];
  snprintf_P(timeText, sizeof(timeText), PSTR("%02d:%02d:%02d"), h, m, s);

  u8g2.firstPage();
  do {
    display_header(F("CLOCK"));
    u8g2.setFont(u8g2_font_ncenB18_tr);
    u8g2.drawStr(12, 38, timeText);
    u8g2.setFont(u8g2_font_6x10_tr);
    if (clockSetMode) {
      display_text(2, 58, F("SET MODE"));
      display_text(2, 70, F("Rotate: +/- 1 min"));
      display_text(2, 82, F("SELECT: finish"));
    } else {
      display_text(2, 58, F("SELECT: set"));
      display_text(2, 70, F("Hold: BACK"));
    }
  } while (u8g2.nextPage());
}
