#include <EEPROM.h>

#include "../apps.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

// 64 characters are stored in EEPROM so notes survive app switching and
// power-off. Layout (unchanged from the original sketch):
//   EEPROM[0..63]  note text, one byte per character
//   EEPROM[100]    0x5A magic byte: the text area has been written at least once
static const uint8_t NOTE_MAX = 64;
static const int NOTE_EEPROM_BASE = 0;
static const int NOTE_MAGIC_ADDRESS = 100;
static const uint8_t NOTE_MAGIC = 0x5A;
static const char NOTE_CHARSET[] PROGMEM =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,!?'-:";
static const uint8_t NOTE_CHARSET_LEN = sizeof(NOTE_CHARSET) - 1;

static char noteText[NOTE_MAX + 1];
static uint8_t noteCursor = 0;

static void saveNotes() {
  for (uint8_t i = 0; i < NOTE_MAX; i++) EEPROM.update(NOTE_EEPROM_BASE + i, noteText[i]);
  EEPROM.update(NOTE_MAGIC_ADDRESS, NOTE_MAGIC);
}

void notesEnter() {
  if (EEPROM.read(NOTE_MAGIC_ADDRESS) == NOTE_MAGIC) {
    for (uint8_t i = 0; i < NOTE_MAX; i++) {
      char c = (char)EEPROM.read(NOTE_EEPROM_BASE + i);
      noteText[i] = (c == '\0' || c == (char)0xFF) ? ' ' : c;
    }
  } else {
    for (uint8_t i = 0; i < NOTE_MAX; i++) noteText[i] = ' ';
  }
  noteText[NOTE_MAX] = '\0';
  noteCursor = 0;
}

void runNotes() {
  int step = input_readEncoderStep();

  if (step != 0) {
    char current = noteText[noteCursor];
    int index = 0;
    for (uint8_t i = 0; i < NOTE_CHARSET_LEN; i++) {
      if ((char)pgm_read_byte(&NOTE_CHARSET[i]) == current) {
        index = i;
        break;
      }
    }
    index = (index + step + NOTE_CHARSET_LEN) % NOTE_CHARSET_LEN;
    noteText[noteCursor] = (char)pgm_read_byte(&NOTE_CHARSET[index]);
  }

  if (selectEvent) {
    selectEvent = false;
    noteCursor = (noteCursor + 1) % NOTE_MAX;
  }

  if (backEvent) {
    saveNotes();
    exitToMenu();
    return;
  }

  u8g2.firstPage();
  do {
    display_header(F("NOTES - EDIT"));
    u8g2.setFont(u8g2_font_6x10_tr);

    for (uint8_t line = 0; line < 4; line++) {
      char row[17];
      for (uint8_t col = 0; col < 16; col++) row[col] = noteText[line * 16 + col];
      row[16] = '\0';
      u8g2.drawStr(0, 28 + line * 12, row);
    }

    uint8_t line = noteCursor / 16;
    uint8_t col = noteCursor % 16;
    u8g2.drawFrame(col * 8, 17 + line * 12, 8, 12);

    display_text(0, 80, F("Rotate: change char"));
    display_text(0, 92, F("Click: next position"));
    display_text(0, 104, F("Space erases a char"));
    display_text(0, 116, F("Hold: save and exit"));
  } while (u8g2.nextPage());
}
