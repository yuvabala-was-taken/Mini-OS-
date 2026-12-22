// Simulated time for host tests. Nothing in the tests sleeps: time only moves
// when a test (or a fake task body) advances it.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

extern uint32_t nowMs;
extern uint32_t nowUs;

static inline uint32_t millis(void) {
  return nowMs;
}
static inline uint32_t micros(void) {
  return nowUs;
}

// Sets both clocks; micros is kept consistent with millis.
static inline void setTime(uint32_t ms) {
  nowMs = ms;
  nowUs = ms * 1000u;
}

// Advances wall time (both clocks).
static inline void advanceMs(uint32_t ms) {
  nowMs += ms;
  nowUs += ms * 1000u;
}

// Advances only the microsecond clock: simulates a task body that takes
// time to execute without crossing a millisecond boundary.
static inline void burnUs(uint32_t us) {
  nowUs += us;
}
