#include "../apps.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

static long calcA = 0;
static long calcB = 0;
static uint8_t calcField = 0;
static uint8_t calcOp = 0;

static const char OP_CHARS[] = {'+', '-', '*', '/'};

void calcEnter() {
  calcA = 0;
  calcB = 0;
  calcField = 0;
  calcOp = 0;
}

static long calcResult() {
  switch (calcOp) {
    case 0: return calcA + calcB;
    case 1: return calcA - calcB;
    case 2: return calcA * calcB;
    case 3: return calcB != 0 ? calcA / calcB : 0;
  }
  return 0;
}

void runCalculator() {
  int step = input_readEncoderStep();

  if (step != 0) {
    if (calcField == 0) calcA += step;
    else if (calcField == 1) calcOp = (calcOp + step + 4) % 4;
    else calcB += step;
  }

  if (selectEvent) {
    selectEvent = false;
    calcField++;
    if (calcField > 2) calcField = 0;
  }

  if (backEvent) {
    exitToMenu();
    return;
  }

  u8g2.firstPage();
  do {
    display_header(F("CALCULATOR"));

    u8g2.setFont(u8g2_font_7x14B_tr);
    char expression[30];
    snprintf_P(expression, sizeof(expression), PSTR("%ld %c %ld"), calcA, OP_CHARS[calcOp], calcB);
    u8g2.drawStr(2, 32, expression);

    u8g2.setFont(u8g2_font_6x10_tr);
    char resultText[25];
    snprintf_P(resultText, sizeof(resultText), PSTR("= %ld"), calcResult());
    u8g2.drawStr(2, 49, resultText);
    display_text(2, 66, F("SELECT: next field"));
    display_text(2, 78, F("Hold: BACK"));
  } while (u8g2.nextPage());
}
