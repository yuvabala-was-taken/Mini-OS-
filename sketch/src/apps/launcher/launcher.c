// Launcher: the "MINI OS MAIN MENU" list. It is app 0 in the registry and
// builds its menu from the registry, so new apps appear automatically.
#include "../../drivers/display.h"
#include "../../kernel/kernel.h"
#include "../apps.h"

#define VISIBLE_ROWS (4)

static int8_t cursor = 0;  // position in the visible (non-hidden) list
static int8_t topRow = 0;

static uint8_t visibleCount(void) {
  AppManager* apps = kernel_apps();
  uint8_t n = 0;
  for (uint8_t id = 0; id < manager_count(apps); id++)
    if (!manager_isHidden(apps, id)) n++;
  return n;
}

// App id of the n-th visible entry.
static uint8_t appIdAt(uint8_t n) {
  AppManager* apps = kernel_apps();
  for (uint8_t id = 0; id < manager_count(apps); id++) {
    if (manager_isHidden(apps, id)) continue;
    if (n == 0) return id;
    n--;
  }
  return NO_APP;
}

static void onInput(InputEvent ev) {
  int8_t count = (int8_t)visibleCount();
  int8_t step = inputStep(ev);

  if (step != 0) {
    cursor += step;
    if (cursor < 0) cursor = count - 1;
    if (cursor >= count) cursor = 0;
    if (cursor < topRow) topRow = cursor;
    if (cursor >= topRow + VISIBLE_ROWS) topRow = cursor - VISIBLE_ROWS + 1;
  } else if (ev == INPUT_SELECT) {
    kernel_launch(appIdAt((uint8_t)cursor));
  }
}

static void onRender(void) {
  display_header(PSTR("MINI OS MAIN MENU"));

  uint8_t count = visibleCount();
  for (uint8_t row = 0; row < VISIBLE_ROWS; row++) {
    uint8_t idx = topRow + row;
    if (idx >= count) break;

    char item[25];
    snprintf_P(item, sizeof(item), PSTR("%d. %S"), idx + 1,
               manager_name(kernel_apps(), appIdAt(idx)));
    display_row(24 + row * 16, item, idx == cursor);
  }
}

static const char NAME[] OS_FLASH = "Launcher";

const AppDescriptor APP_LAUNCHER OS_FLASH = {
    NAME, NULL, NULL, NULL, onInput, onRender, NULL, 0, APP_FLAG_HIDDEN,
};
