// Input driver: KY-040 rotary encoder (interrupt driven) and its push button.
//
// Turns raw hardware activity into InputEvents for the kernel:
//   encoder detent clockwise        -> INPUT_RIGHT
//   encoder detent counter-clockwise -> INPUT_LEFT
//   button released before 500 ms   -> INPUT_SELECT
//   button released after >= 500 ms -> INPUT_BACK
// The click sound on release is kept from the original sketch.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "../framework/app.h"

void input_begin(void);

// Returns the next pending event, or INPUT_NONE. Never blocks.
InputEvent input_poll(void);
