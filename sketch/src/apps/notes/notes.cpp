// Notes: a 64-character note kept in EEPROM.
//
// EEPROM layout (unchanged from the original sketch, so existing notes
// survive the upgrade):
//   EEPROM[0..63]  note text, one byte per character
//   EEPROM[100]    0x5A magic byte: the text area has been written at least once
//
// Saving happens in onExit(), i.e. on the long press that returns to the
// launcher, exactly as before. EEPROM.update() only writes cells that
// changed, which limits wear (~100k write cycles per cell).
#include <EEPROM.h>

#include "../../drivers/display.h"
#include "../apps.h"
#include "notes_logic.h"

static const int NOTE_EEPROM_BASE = 0;
static const int NOTE_MAGIC_ADDRESS = 100;
static const uint8_t NOTE_MAGIC = 0x5A;

static char noteText[NOTE_MAX + 1];
static uint8_t noteCursor = 0;

static void onInit() {
  bool hasNote = EEPROM.read(NOTE_MAGIC_ADDRESS) == NOTE_MAGIC;
  for (uint8_t i = 0; i < NOTE_MAX; i++)
    noteText[i] = hasNote ? notes_fromEeprom(EEPROM.read(NOTE_EEPROM_BASE + i)) : ' ';
  noteText[NOTE_MAX] = '\0';
  noteCursor = 0;
}

static void onExit() {
  for (uint8_t i = 0; i < NOTE_MAX; i++) EEPROM.update(NOTE_EEPROM_BASE + i, noteText[i]);
  EEPROM.update(NOTE_MAGIC_ADDRESS, NOTE_MAGIC);
}

static void onInput(InputEvent ev) {
  int8_t step = inputStep(ev);
  if (step != 0) noteText[noteCursor] = notes_cycle(noteText[noteCursor], step);
  else if (ev == INPUT_SELECT) noteCursor = (uint8_t)((noteCursor + 1) % NOTE_MAX);
}

static void onRender() {
  display_header(F("NOTES - EDIT"));
  u8g2.setFont(u8g2_font_6x10_tr);

  for (uint8_t line = 0; line < 4; line++) {
    char row[17];
    memcpy(row, &noteText[line * 16], 16);
    row[16] = '\0';
    u8g2.drawStr(0, 28 + line * 12, row);
  }

  // Frame around the character being edited.
  uint8_t line = noteCursor / 16;
  uint8_t col = noteCursor % 16;
  u8g2.drawFrame(col * 8, 17 + line * 12, 8, 12);

  display_text(0, 80, F("Rotate: change char"));
  display_text(0, 92, F("Click: next position"));
  display_text(0, 104, F("Space erases a char"));
  display_text(0, 116, F("Hold: save and exit"));
}

static const char NAME[] OS_FLASH = "Notes";

const AppDescriptor APP_NOTES OS_FLASH = {
    NAME, onInit, nullptr, nullptr, onInput, onRender, onExit, 0, APP_FLAG_NONE,
};
