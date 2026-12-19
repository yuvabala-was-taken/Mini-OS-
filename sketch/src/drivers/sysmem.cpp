#include "sysmem.h"

#include <Arduino.h>

// Symbols provided by the avr-libc linker script / malloc implementation.
extern uint8_t __heap_start;
extern uint8_t* __brkval;  // top of the heap, 0 until the first malloc

static const uint8_t PAINT = 0xC5;

static uint16_t freeNow_ = 0;
static uint16_t neverUsed_ = 0;
static uint32_t sampledAt_ = 0;

// Runs from the .init3 section: after the stack pointer is set up and before
// .data/.bss are initialised and before main(). Nothing is on the stack yet,
// so every byte from the end of .bss to the top of RAM can be painted.
// "naked" = no prologue/epilogue, because there is no caller to return to:
// the init sections simply fall through into each other.
void sysmem_paintStack() __attribute__((naked, used, section(".init3")));
void sysmem_paintStack() {
  uint8_t* p = &__heap_start;
  while (p <= (uint8_t*)RAMEND) *p++ = PAINT;
}

static uint8_t* heapTop() {
  return __brkval ? __brkval : &__heap_start;
}

void sysmem_sample() {
  uint8_t marker;  // its address approximates the current stack pointer
  uint8_t* top = heapTop();
  freeNow_ = (uint16_t)(&marker - top);

  uint16_t n = 0;
  for (uint8_t* p = top; p < &marker && *p == PAINT; p++) n++;
  neverUsed_ = n;
  sampledAt_ = millis();
}

uint16_t sysmem_staticBytes() {
  return (uint16_t)(&__heap_start - (uint8_t*)RAMSTART);
}

uint16_t sysmem_heapBytes() {
  return (uint16_t)(heapTop() - &__heap_start);
}

uint16_t sysmem_freeNow() {
  return freeNow_;
}

uint16_t sysmem_neverUsed() {
  return neverUsed_;
}

uint16_t sysmem_stackPeak() {
  // Everything above (heap top + never used) has been used by the stack.
  return (uint16_t)((uint8_t*)RAMEND + 1 - (heapTop() + neverUsed_));
}

uint32_t sysmem_sampledAtMs() {
  return sampledAt_;
}

uint16_t sysmem_totalBytes() {
  return (uint16_t)(RAMEND + 1 - RAMSTART);
}
