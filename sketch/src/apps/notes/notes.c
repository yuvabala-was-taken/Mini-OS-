// Notes: a 64-character note kept in EEPROM.
//
// EEPROM layout (unchanged from the original sketch, so existing notes
// survive the upgrade):
//   EEPROM[0..63]  note text, one byte per character
//   EEPROM[100]    0x5A magic byte: the text area has been written at least once
//
// Saving happens in onExit(), i.e. on the long press that returns to the
// launcher, exactly as before. eeprom_update_byte writes only changed cells, which limits wear (~100k write cycles per cell).
#include <avr/eeprom.h>

#include "../../drivers/display.h"
#include "../apps.h"
#include "notes_logic.h"

#define NOTE_EEPROM_BASE (0)
#define NOTE_MAGIC_ADDRESS (100)
#define NOTE_MAGIC (0x5A)

static char noteText[NOTE_MAX + 1];
static uint8_t noteCursor = 0;

static void onInit(void) {
  bool hasNote = eeprom_read_byte((const uint8_t*)(uintptr_t)(NOTE_MAGIC_ADDRESS)) == NOTE_MAGIC;
  for (uint8_t i = 0; i < NOTE_MAX; i++)
    noteText[i] = hasNote ? notes_fromEeprom(eeprom_read_byte((const uint8_t*)(uintptr_t)(NOTE_EEPROM_BASE + i))) : ' ';
  noteText[NOTE_MAX] = '\0';
  noteCursor = 0;
}

static void onExit(void) {
  for (uint8_t i = 0; i < NOTE_MAX; i++) eeprom_update_byte((uint8_t*)(uintptr_t)(NOTE_EEPROM_BASE + i), noteText[i]);
  eeprom_update_byte((uint8_t*)(uintptr_t)(NOTE_MAGIC_ADDRESS), NOTE_MAGIC);
}

static void onInput(InputEvent ev) {
  int8_t step = inputStep(ev);
  if (step != 0) noteText[noteCursor] = notes_cycle(noteText[noteCursor], step);
  else if (ev == INPUT_SELECT) noteCursor = (uint8_t)((noteCursor + 1) % NOTE_MAX);
}

static void onRender(void) {
  display_header(PSTR("NOTES - EDIT"));
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);

  for (uint8_t line = 0; line < 4; line++) {
    char row[17];
    memcpy(row, &noteText[line * 16], 16);
    row[16] = '\0';
    u8g2_DrawStr(&u8g2, 0, 28 + line * 12, row);
  }

  // Frame around the character being edited.
  uint8_t line = noteCursor / 16;
  uint8_t col = noteCursor % 16;
  u8g2_DrawFrame(&u8g2, col * 8, 17 + line * 12, 8, 12);

  display_text(0, 80, PSTR("Rotate: change char"));
  display_text(0, 92, PSTR("Click: next position"));
  display_text(0, 104, PSTR("Space erases a char"));
  display_text(0, 116, PSTR("Hold: save and exit"));
}

static const char NAME[] OS_FLASH = "Notes";

const AppDescriptor APP_NOTES OS_FLASH = {
    NAME, onInit, NULL, NULL, onInput, onRender, onExit, 0, APP_FLAG_NONE,
};
