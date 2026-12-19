#include "../apps.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

static const char NAME_0[] PROGMEM = "Calculator";
static const char NAME_1[] PROGMEM = "Clock";
static const char NAME_2[] PROGMEM = "Stopwatch";
static const char NAME_3[] PROGMEM = "Notes";
static const char NAME_4[] PROGMEM = "Flappy Bird";
static const char* const MENU_ITEMS[] PROGMEM = {NAME_0, NAME_1, NAME_2, NAME_3, NAME_4};

static const uint8_t MENU_COUNT = 5;
static const uint8_t VISIBLE_ROWS = 4;

static int cursor = 0;
static int topRow = 0;

AppId currentApp = APP_NONE;

// App initialization flags: switching apps does not reset their state.
static bool initialized[6];

static void open(AppId id, void (*enter)()) {
  currentApp = id;
  if (!initialized[id]) {
    enter();
    initialized[id] = true;
  }
}

void exitToMenu() {
  currentApp = APP_NONE;
  backEvent = false;
  selectEvent = false;
}

void runMenu() {
  int step = input_readEncoderStep();

  if (step != 0) {
    cursor += step;
    if (cursor < 0) cursor = MENU_COUNT - 1;
    if (cursor >= MENU_COUNT) cursor = 0;
    if (cursor < topRow) topRow = cursor;
    if (cursor >= topRow + VISIBLE_ROWS) topRow = cursor - VISIBLE_ROWS + 1;
  }

  if (selectEvent) {
    selectEvent = false;
    if (cursor == 0) open(APP_CALC, calcEnter);
    else if (cursor == 1) open(APP_CLOCK, clockEnter);
    else if (cursor == 2) open(APP_STOPWATCH, stopwatchEnter);
    else if (cursor == 3) open(APP_NOTES, notesEnter);
    else if (cursor == 4) open(APP_GAME, gameEnter);
  }

  backEvent = false;

  u8g2.firstPage();
  do {
    display_header(F("MINI OS MAIN MENU"));

    for (uint8_t row = 0; row < VISIBLE_ROWS; row++) {
      int idx = topRow + row;
      if (idx >= MENU_COUNT) break;

      char item[25];
      snprintf_P(item, sizeof(item), PSTR("%d. %S"), idx + 1,
                 (const char*)pgm_read_ptr(&MENU_ITEMS[idx]));
      display_row(24 + row * 16, item, idx == cursor);
    }
  } while (u8g2.nextPage());
}
