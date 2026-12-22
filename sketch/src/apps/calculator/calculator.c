// Calculator: rotate to edit the selected field (A, operator, B), SELECT to
// move to the next field. State is kept while the app is in the background.
#include "../../drivers/display.h"
#include "../apps.h"
#include "calc_logic.h"

static int32_t calcA = 0;
static int32_t calcB = 0;
static uint8_t calcField = 0;  // 0 = A, 1 = operator, 2 = B
static uint8_t calcOp = CALC_ADD;

static const char OP_CHARS[] = {'+', '-', '*', '/'};

static void onInit(void) {
  calcA = 0;
  calcB = 0;
  calcField = 0;
  calcOp = CALC_ADD;
}

static void onInput(InputEvent ev) {
  int8_t step = inputStep(ev);
  if (step != 0) {
    if (calcField == 0) calcA += step;
    else if (calcField == 1) calcOp = calc_nextOp(calcOp, step);
    else calcB += step;
  } else if (ev == INPUT_SELECT) {
    calcField = (uint8_t)((calcField + 1) % 3);
  }
}

static void onRender(void) {
  display_header(PSTR("CALCULATOR"));

  u8g2_SetFont(&u8g2, u8g2_font_7x14B_tr);
  char text[30];
  snprintf_P(text, sizeof(text), PSTR("%ld %c %ld"), (long)calcA, OP_CHARS[calcOp], (long)calcB);
  u8g2_DrawStr(&u8g2, 2, 32, text);

  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
  snprintf_P(text, sizeof(text), PSTR("= %ld"), (long)calc_apply(calcA, calcOp, calcB));
  u8g2_DrawStr(&u8g2, 2, 49, text);
  display_text(2, 66, PSTR("SELECT: next field"));
  display_text(2, 78, PSTR("Hold: BACK"));
}

static const char NAME[] OS_FLASH = "Calculator";

const AppDescriptor APP_CALCULATOR OS_FLASH = {
    NAME, onInit, NULL, NULL, onInput, onRender, NULL, 0, APP_FLAG_NONE,
};
