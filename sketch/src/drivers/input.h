// Input driver: KY-040 rotary encoder (interrupt driven) and its push button.
#pragma once

#include <Arduino.h>

void input_begin();

// Samples the push button. On release sets selectEvent (short press) or
// backEvent (held >= LONG_PRESS_MS) and plays the click sound.
void input_pollButton();

// Returns -1, 0 or +1 and clears the accumulated encoder movement.
int input_readEncoderStep();

extern bool selectEvent;
extern bool backEvent;
