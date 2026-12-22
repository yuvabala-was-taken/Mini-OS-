// Rollover-safe time arithmetic.
//
// millis() and micros() return uint32_t and wrap to 0 after 2^32 ticks
// (~49.7 days for millis, ~71.6 minutes for micros). Comparing timestamps
// directly (`now >= deadline`) breaks at the wrap. Instead:
//
//   * elapsed time is `now - since` in unsigned arithmetic. Modular
//     subtraction gives the right answer across a wrap, as long as the real
//     interval is shorter than 2^32 ticks.
//   * "has the deadline passed?" looks at the sign of `now - deadline`
//     reinterpreted as int32_t. That is correct as long as now and deadline
//     are within 2^31 ticks (~24.8 days of millis) of each other, which holds
//     for every timer in this project (the longest period is seconds).
//
// Header-only and free of Arduino includes so it can be unit-tested.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

static inline uint32_t timing_elapsed(uint32_t now, uint32_t since) {
  return now - since;
}

static inline bool timing_reached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

// Next deadline for a periodic activity that was due at `deadline`.
//
// Normally this is deadline + period, which keeps a fixed phase: a task that
// runs 3 ms late still has its next run on the original grid, so lateness
// does not accumulate as drift.
//
// If the activity is so late that deadline + period has already passed
// (it missed one or more whole periods), the missed runs are skipped and the
// grid is re-anchored at now + period. Replaying missed runs back to back
// would starve every other task, which is worse for a UI than a skipped tick.
static inline uint32_t timing_nextDeadline(uint32_t deadline, uint32_t period, uint32_t now) {
  uint32_t next = deadline + period;
  if (timing_reached(now, next)) next = now + period;
  return next;
}
