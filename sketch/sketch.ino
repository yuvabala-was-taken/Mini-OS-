// Mini-OS for Arduino Uno: entry point.
//
// The code lives in src/ (the Arduino build compiles src/ recursively).
#include <Arduino.h>

#include "src/apps/apps.h"
#include "src/drivers/display.h"
#include "src/drivers/input.h"

void setup() {
  input_begin();
  display_begin();
}

void loop() {
  input_pollButton();

  if (currentApp == APP_NONE) runMenu();
  else if (currentApp == APP_CALC) runCalculator();
  else if (currentApp == APP_CLOCK) runClock();
  else if (currentApp == APP_STOPWATCH) runStopwatch();
  else if (currentApp == APP_NOTES) runNotes();
  else if (currentApp == APP_GAME) runFlappyBird();
}
