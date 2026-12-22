#pragma once
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <stdlib.h>

void board_begin(void);
uint32_t millis(void);
uint32_t micros(void);
void beep(uint16_t hz, uint16_t durationMs);
