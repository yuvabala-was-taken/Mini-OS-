// Mini-OS compile-time configuration.
//
// Pin assignments match diagram.json (Wokwi) and the original sketch:
//   KY-040 rotary encoder: CLK -> D2 (INT0), DT -> D3, SW -> D4
//   Passive buzzer:        D8
//   SH1107 128x128 OLED:   I2C on A4 (SDA) / A5 (SCL)
#pragma once

#include <stdint.h>

static const uint8_t PIN_ENC_CLK = 2;
static const uint8_t PIN_ENC_DT = 3;
static const uint8_t PIN_ENC_SW = 4;
static const uint8_t PIN_BUZZER = 8;

// A press held at least this long is a BACK event, shorter is SELECT.
static const uint16_t LONG_PRESS_MS = 500;
