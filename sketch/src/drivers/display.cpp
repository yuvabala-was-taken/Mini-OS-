#include "display.h"

U8G2_SH1107_128X128_1_HW_I2C u8g2(U8G2_R0);

void display_begin() {
  u8g2.begin();
  u8g2.setContrast(255);
}

void display_frame(DrawFn draw) {
  u8g2.firstPage();
  do {
    draw();
  } while (u8g2.nextPage());
}

void display_text(int x, int y, const __FlashStringHelper* text) {
  // U8g2 derives from Arduino's Print class, so print() can read the string
  // straight from flash. The cursor y is the text baseline, as with drawStr().
  u8g2.setCursor(x, y);
  u8g2.print(text);
}

void display_header(const __FlashStringHelper* title) {
  u8g2.setFont(u8g2_font_6x10_tr);
  display_text(0, 9, title);
  u8g2.drawLine(0, 11, 127, 11);
}

void display_row(int y, const char* text, bool selected) {
  u8g2.setFont(u8g2_font_6x10_tr);
  if (selected) {
    u8g2.setDrawColor(1);
    u8g2.drawBox(0, y - 9, 128, 12);
    u8g2.setDrawColor(0);
    u8g2.drawStr(4, y, text);
    u8g2.setDrawColor(1);
  } else {
    u8g2.setDrawColor(1);
    u8g2.drawStr(4, y, text);
  }
}
