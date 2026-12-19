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

// The encoder ISR counts every CLK edge. A KY-040 produces two CLK edges
// (fall + rise) per detent, so two counts make one step. The original sketch
// got the same one-step-per-detent result only because a frame took longer
// to draw than a detent takes to turn; the kernel polls input much more
// often than it redraws, so the counting has to be explicit.
static const uint8_t ENCODER_COUNTS_PER_DETENT = 2;
// A partial detent left over (contact bounce) is dropped after this long
// without movement, so it cannot shift the step phase permanently.
static const uint16_t ENCODER_IDLE_RESET_MS = 150;

// ---- Optional features (set to 0 to save flash/SRAM) ----

#ifndef MINIOS_ENABLE_SYSMON
#define MINIOS_ENABLE_SYSMON 1  // System Monitor / task manager app
#endif

#ifndef MINIOS_ENABLE_HEARTBEAT
#define MINIOS_ENABLE_HEARTBEAT 1  // blinks the on-board LED (D13) as a background task
#endif

static const uint16_t HEARTBEAT_PERIOD_MS = 500;
static const uint16_t MEMWATCH_PERIOD_MS = 1000;
