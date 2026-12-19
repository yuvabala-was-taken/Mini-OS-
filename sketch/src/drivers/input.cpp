#include "input.h"

#include <Arduino.h>

#include "../config.h"
#include "../kernel/timing.h"

// Written by the ISR, read and cleared by input_poll(). volatile + reading
// with interrupts disabled makes the 16-bit access atomic on the 8-bit AVR.
static volatile int16_t encoderCounts = 0;
static volatile uint8_t lastCLK = HIGH;

static int16_t pendingCounts = 0;  // counts not yet turned into a full step
static uint32_t lastMovementMs = 0;

static bool btnDown = false;
static uint32_t btnDownAt = 0;

// Same decoding as the original sketch: on every CLK edge, the direction is
// given by whether DT differs from CLK.
static void encoderISR() {
  uint8_t clkState = digitalRead(PIN_ENC_CLK);
  if (clkState != lastCLK) {
    if (digitalRead(PIN_ENC_DT) != clkState)
      encoderCounts++;
    else
      encoderCounts--;
  }
  lastCLK = clkState;
}

void input_begin() {
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);

  lastCLK = digitalRead(PIN_ENC_CLK);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), encoderISR, CHANGE);
}

static InputEvent pollButton(uint32_t now) {
  bool pressed = digitalRead(PIN_ENC_SW) == LOW;

  if (pressed && !btnDown) {
    btnDown = true;
    btnDownAt = now;
  } else if (!pressed && btnDown) {
    btnDown = false;
    tone(PIN_BUZZER, 1800, 30);  // non-blocking: Timer2 stops it
    return timing::elapsed(now, btnDownAt) >= LONG_PRESS_MS ? INPUT_BACK : INPUT_SELECT;
  }
  return INPUT_NONE;
}

static InputEvent pollEncoder(uint32_t now) {
  noInterrupts();
  int16_t counts = encoderCounts;
  encoderCounts = 0;
  interrupts();

  if (counts != 0) {
    pendingCounts += counts;
    lastMovementMs = now;
  } else if (pendingCounts != 0 &&
             timing::elapsed(now, lastMovementMs) >= ENCODER_IDLE_RESET_MS &&
             pendingCounts > -(int16_t)ENCODER_COUNTS_PER_DETENT &&
             pendingCounts < (int16_t)ENCODER_COUNTS_PER_DETENT) {
    pendingCounts = 0;  // drop a leftover half detent
  }

  // One event per call; a fast spin is delivered over several polls.
  if (pendingCounts >= (int16_t)ENCODER_COUNTS_PER_DETENT) {
    pendingCounts -= ENCODER_COUNTS_PER_DETENT;
    return INPUT_RIGHT;
  }
  if (pendingCounts <= -(int16_t)ENCODER_COUNTS_PER_DETENT) {
    pendingCounts += ENCODER_COUNTS_PER_DETENT;
    return INPUT_LEFT;
  }
  return INPUT_NONE;
}

InputEvent input_poll() {
  uint32_t now = millis();
  InputEvent ev = pollButton(now);
  if (ev != INPUT_NONE) return ev;
  return pollEncoder(now);
}
