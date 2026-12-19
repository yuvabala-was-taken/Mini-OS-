#include "../apps.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

// Uses millis(), so it keeps counting while another app is visible.
static unsigned long stopwatchStartedAt = 0;
static unsigned long stopwatchElapsedBeforePause = 0;
static bool stopwatchRunning = false;

void stopwatchEnter() {
  stopwatchStartedAt = millis();
  stopwatchElapsedBeforePause = 0;
  stopwatchRunning = false;
}

static unsigned long stopwatchElapsed() {
  if (stopwatchRunning) return stopwatchElapsedBeforePause + (millis() - stopwatchStartedAt);
  return stopwatchElapsedBeforePause;
}

void runStopwatch() {
  int step = input_readEncoderStep();

  if (selectEvent) {
    selectEvent = false;
    if (stopwatchRunning) {
      stopwatchElapsedBeforePause += millis() - stopwatchStartedAt;
      stopwatchRunning = false;
    } else {
      stopwatchStartedAt = millis();
      stopwatchRunning = true;
    }
  }

  if (step != 0 && !stopwatchRunning) {
    stopwatchElapsedBeforePause = 0;
    stopwatchStartedAt = millis();
  }

  if (backEvent) {
    exitToMenu();
    return;
  }

  unsigned long elapsed = stopwatchElapsed();
  unsigned long totalSeconds = elapsed / 1000UL;
  unsigned int minutes = (totalSeconds / 60UL) % 100;
  unsigned int seconds = totalSeconds % 60UL;
  unsigned int centiseconds = (elapsed % 1000UL) / 10UL;

  char timeText[16];
  snprintf_P(timeText, sizeof(timeText), PSTR("%02u:%02u.%02u"), minutes, seconds, centiseconds);

  u8g2.firstPage();
  do {
    display_header(F("STOPWATCH"));
    u8g2.setFont(u8g2_font_ncenB18_tr);
    u8g2.drawStr(10, 40, timeText);
    u8g2.setFont(u8g2_font_6x10_tr);
    if (stopwatchRunning) display_text(2, 62, F("RUNNING"));
    else display_text(2, 62, F("PAUSED"));
    display_text(2, 76, F("SELECT: start/pause"));
    display_text(2, 88, F("Rotate when paused: reset"));
    display_text(2, 100, F("Hold: BACK"));
  } while (u8g2.nextPage());
}
