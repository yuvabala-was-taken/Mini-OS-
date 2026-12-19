// Simulated time for host tests. Nothing in the tests sleeps: time only moves
// when a test (or a fake task body) advances it.
#pragma once

#include <stdint.h>

namespace fake {

extern uint32_t nowMs;
extern uint32_t nowUs;

inline uint32_t millis() {
  return nowMs;
}
inline uint32_t micros() {
  return nowUs;
}

// Sets both clocks; micros is kept consistent with millis.
inline void setTime(uint32_t ms) {
  nowMs = ms;
  nowUs = ms * 1000u;
}

// Advances wall time (both clocks).
inline void advanceMs(uint32_t ms) {
  nowMs += ms;
  nowUs += ms * 1000u;
}

// Advances only the microsecond clock: simulates a task body that takes
// time to execute without crossing a millisecond boundary.
inline void burnUs(uint32_t us) {
  nowUs += us;
}

}  // namespace fake
