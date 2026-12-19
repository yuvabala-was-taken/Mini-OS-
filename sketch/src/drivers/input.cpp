#include "input.h"
#include "../config.h"

static volatile int encoderDelta = 0;
static volatile uint8_t lastCLK = HIGH;

static bool btnDown = false;
static unsigned long btnDownAt = 0;

bool selectEvent = false;
bool backEvent = false;

static void encoderISR() {
  uint8_t clkState = digitalRead(PIN_ENC_CLK);

  if (clkState != lastCLK) {
    if (digitalRead(PIN_ENC_DT) != clkState)
      encoderDelta++;
    else
      encoderDelta--;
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

int input_readEncoderStep() {
  noInterrupts();
  int d = encoderDelta;
  encoderDelta = 0;
  interrupts();

  if (d > 0) return 1;
  if (d < 0) return -1;
  return 0;
}

void input_pollButton() {
  bool pressed = digitalRead(PIN_ENC_SW) == LOW;

  if (pressed && !btnDown) {
    btnDown = true;
    btnDownAt = millis();
  } else if (!pressed && btnDown) {
    btnDown = false;

    unsigned long held = millis() - btnDownAt;
    if (held >= LONG_PRESS_MS)
      backEvent = true;
    else
      selectEvent = true;

    tone(PIN_BUZZER, 1800, 30);
  }
}
