// Display driver: owns the U8g2 object for the SH1107 128x128 OLED.
//
// U8g2 runs in page mode ("_1_" constructor): only one 128x8 pixel page
// (128 bytes) is buffered in SRAM, and the draw callback is replayed once per
// page. A full 128x128 frame buffer would need 2 KB, which is all the SRAM
// an Uno has, so page mode is a hard requirement, not a style choice.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "board.h"
#include <u8g2.h>
#include <stdio.h>

extern u8g2_t u8g2;

typedef void (*DrawFn)(void);

void display_begin(void);

// Draws one full frame by running draw() once per page. This blocks until the
// frame has been sent over I2C (tens of milliseconds).
void display_frame(DrawFn draw);

// Text helpers. Strings passed with PSTR("...") stay in flash instead of being
// copied into SRAM at boot.
void display_text(int x, int y, const char* text);
void display_header(const char* title);
void display_row(int y, const char* text, bool selected);
