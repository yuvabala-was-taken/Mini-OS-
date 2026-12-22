// Tiny portability layer so the kernel, scheduler and application framework
// compile both for the AVR (Arduino Uno) and for a desktop computer (unit
// tests).
//
// On the AVR, constant tables live in flash (PROGMEM) and have to be read
// with special instructions. On a desktop there is a single address space, so
// the same macros become plain memory reads.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__AVR__)
#include <avr/pgmspace.h>
#define OS_FLASH PROGMEM
#define OS_STR(s) PSTR(s)
static inline const void* os_flashReadPtr(const void* const* p) {
  return pgm_read_ptr(p);
}
static inline void os_flashRead(void* dst, const void* src, size_t n) {
  memcpy_P(dst, src, n);
}
#else
#define OS_FLASH
#define OS_STR(s) (s)
static inline const void* os_flashReadPtr(const void* const* p) {
  return *p;
}
static inline void os_flashRead(void* dst, const void* src, size_t n) {
  memcpy(dst, src, n);
}
#endif
