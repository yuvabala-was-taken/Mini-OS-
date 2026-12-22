// Notes character editing (host-testable).
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "../../kernel/platform.h"

#define NOTE_MAX (64)

// Characters reachable with the encoder, in order. Index 0 (space) erases.
static const char NOTE_CHARSET[] OS_FLASH =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,!?'-:";
#define NOTE_CHARSET_LEN (sizeof(NOTE_CHARSET) - 1)

static inline char notes_charAt(uint8_t index) {
  char c;
  os_flashRead(&c, &NOTE_CHARSET[index], 1);
  return c;
}

// Next/previous character in the set, wrapping at both ends. A character
// that is not in the set (e.g. read from old EEPROM content) is treated as
// a space, as in the original sketch.
static inline char notes_cycle(char current, int8_t step) {
  int16_t index = 0;
  for (uint8_t i = 0; i < NOTE_CHARSET_LEN; i++) {
    if (notes_charAt(i) == current) {
      index = i;
      break;
    }
  }
  index = (int16_t)((index + step + NOTE_CHARSET_LEN) % NOTE_CHARSET_LEN);
  return notes_charAt((uint8_t)index);
}

// Bytes read from EEPROM: erased (0xFF) and NUL cells show as spaces.
static inline char notes_fromEeprom(uint8_t raw) {
  return (raw == 0x00 || raw == 0xFF) ? ' ' : (char)raw;
}
