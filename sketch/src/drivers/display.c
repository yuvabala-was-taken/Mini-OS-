#include "display.h"
#include <util/delay.h>

u8g2_t u8g2;

static void transfer(uint8_t flags) {
  TWCR = _BV(TWEN) | _BV(TWINT) | flags;
  while (!(TWCR & _BV(TWINT))) {}
}

static uint8_t oledByte(u8x8_t* dev, uint8_t msg, uint8_t len, void* data) {
  switch (msg) {
    case U8X8_MSG_BYTE_INIT:
      PORTC |= _BV(PC4) | _BV(PC5);
      TWSR = 0;
      TWBR = (F_CPU / 400000UL - 16) / 2;
      break;
    case U8X8_MSG_BYTE_START_TRANSFER:
      transfer(_BV(TWSTA));
      TWDR = u8x8_GetI2CAddress(dev);
      transfer(0);
      break;
    case U8X8_MSG_BYTE_SEND:
      for (uint8_t i = 0; i < len; i++) {
        TWDR = ((uint8_t*)data)[i];
        transfer(0);
      }
      break;
    case U8X8_MSG_BYTE_END_TRANSFER:
      TWCR = _BV(TWINT) | _BV(TWEN) | _BV(TWSTO);
      while (TWCR & _BV(TWSTO)) {}
      break;
    default: return 0;
  }
  return 1;
}

static uint8_t oledDelay(u8x8_t* dev, uint8_t msg, uint8_t arg, void* data) {
  (void)dev;
  (void)data;
  if (msg == U8X8_MSG_DELAY_MILLI) {
    while (arg--) _delay_ms(1);
  }
  return 1;
}

void display_begin(void) {
  u8g2_Setup_sh1107_i2c_128x128_1(&u8g2, U8G2_R0, oledByte, oledDelay);
  u8g2_SetI2CAddress(&u8g2, 0x3c << 1);
  u8g2_InitDisplay(&u8g2);
  u8g2_ClearDisplay(&u8g2);
  u8g2_SetPowerSave(&u8g2, 0);
  u8g2_SetContrast(&u8g2, 255);
}

void display_frame(DrawFn draw) {
  u8g2_FirstPage(&u8g2);
  do {
    draw();
  } while (u8g2_NextPage(&u8g2));
}

void display_text(int x, int y, const char* text) {
  uint8_t c;
  while ((c = pgm_read_byte(text++))) x += u8g2_DrawGlyph(&u8g2, x, y, c);
}

void display_header(const char* title) {
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
  display_text(0, 9, title);
  u8g2_DrawLine(&u8g2, 0, 11, 127, 11);
}

void display_row(int y, const char* text, bool selected) {
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
  if (selected) {
    u8g2_SetDrawColor(&u8g2, 1);
    u8g2_DrawBox(&u8g2, 0, y - 9, 128, 12);
    u8g2_SetDrawColor(&u8g2, 0);
    u8g2_DrawStr(&u8g2, 4, y, text);
    u8g2_SetDrawColor(&u8g2, 1);
  } else {
    u8g2_SetDrawColor(&u8g2, 1);
    u8g2_DrawStr(&u8g2, 4, y, text);
  }
}
