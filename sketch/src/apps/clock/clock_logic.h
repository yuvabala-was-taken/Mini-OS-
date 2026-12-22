// Clock time arithmetic (host-testable).
//
// The clock is "seconds since the clock app was first opened" plus a user
// offset in seconds, shown modulo 24 hours. Because it is derived from
// millis(), it keeps running while other apps are in the foreground, with no
// background task needed.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "../../kernel/timing.h"

typedef struct {
  uint8_t h, m, s;
} ClockTime;

#define SECONDS_PER_DAY (86400L)

// Seconds of the day (0..86399). Uses rollover-safe elapsed time, so the
// clock does not jump when millis() wraps after ~49.7 days.
//
// Bug fix versus the original sketch: setting the clock below 00:00 used to
// produce negative fields (e.g. "00:-1:00"); the value now wraps to 23:59.
static inline uint32_t clock_secondOfDay(int32_t offsetSeconds, uint32_t baseMs, uint32_t nowMs) {
  int32_t elapsedS = (int32_t)(timing_elapsed(nowMs, baseMs) / 1000UL % (uint32_t)SECONDS_PER_DAY);
  int32_t t = (offsetSeconds % SECONDS_PER_DAY + elapsedS) % SECONDS_PER_DAY;
  if (t < 0) t += SECONDS_PER_DAY;
  return (uint32_t)t;
}

static inline ClockTime clock_split(uint32_t secondOfDay) {
  ClockTime t;
  t.h = (uint8_t)(secondOfDay / 3600UL);
  t.m = (uint8_t)(secondOfDay / 60UL % 60UL);
  t.s = (uint8_t)(secondOfDay % 60UL);
  return t;
}

// Keeps the stored offset small so it can never overflow however long the
// encoder is turned.
static inline int32_t clock_adjust(int32_t offsetSeconds, int8_t minutes) {
  return (offsetSeconds + minutes * 60L) % SECONDS_PER_DAY;
}
