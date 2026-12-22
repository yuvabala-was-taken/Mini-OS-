#include "board.h"
#include <util/atomic.h>
#include "../config.h"

static volatile uint32_t ticks;
static volatile uint16_t edges;

void board_begin(void) {
  // Timer0 counts in 4 us units, with a compare interrupt every millisecond.
  TCCR0A = _BV(WGM01);
  OCR0A = 249;
  TIMSK0 = _BV(OCIE0A);
  TCCR0B = _BV(CS01) | _BV(CS00);
  DDRB |= _BV(PIN_BUZZER - 8);
  sei();
}

ISR(TIMER0_COMPA_vect) {
  ticks++;
}

uint32_t millis(void) {
  uint32_t ms;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { ms = ticks; }
  return ms;
}

uint32_t micros(void) {
  uint32_t ms;
  uint8_t count;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    ms = ticks;
    count = TCNT0;
    // Account for a pending interrupt after the counter has rolled over.
    if ((TIFR0 & _BV(OCF0A)) && count < 249) ms++;
  }
  return ms * 1000UL + count * 4UL;
}

void beep(uint16_t hz, uint16_t durationMs) {
  // Timer2 in CTC mode, prescaler 32, two edges per cycle.
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    TCCR2B = 0;
    TCCR2A = _BV(WGM21);
    TCNT2 = 0;
    OCR2A = F_CPU / 64UL / hz - 1;
    edges = 2UL * hz * durationMs / 1000UL;
    TIFR2 = _BV(OCF2A);
    TIMSK2 = _BV(OCIE2A);
    TCCR2B = _BV(CS21) | _BV(CS20);
  }
}

ISR(TIMER2_COMPA_vect) {
  PINB = _BV(PIN_BUZZER - 8);
  if (--edges == 0) {
    TCCR2B = 0;
    TIMSK2 = 0;
    PORTB &= ~_BV(PIN_BUZZER - 8);
  }
}
