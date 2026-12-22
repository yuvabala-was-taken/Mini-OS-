// Stopwatch state machine (host-testable).
//
// Time is measured from millis() timestamps, not by counting ticks, so the
// stopwatch keeps exact time while it is in the background and needs no task
// of its own. Rollover-safe up to ~49.7 days of elapsed time.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "../../kernel/timing.h"

typedef struct {
  uint32_t startedAt;       // millis() when the current run started
  uint32_t elapsedBefore;   // accumulated time of previous runs
  bool running;
} Stopwatch;

static inline void stopwatch_reset(Stopwatch* sw, uint32_t now) {
  sw->startedAt = now;
  sw->elapsedBefore = 0;
  sw->running = false;
}

static inline uint32_t stopwatch_elapsed(const Stopwatch* sw, uint32_t now) {
  return sw->running ? sw->elapsedBefore + timing_elapsed(now, sw->startedAt) : sw->elapsedBefore;
}

// SELECT: start <-> pause.
static inline void stopwatch_toggle(Stopwatch* sw, uint32_t now) {
  if (sw->running) {
    sw->elapsedBefore += timing_elapsed(now, sw->startedAt);
    sw->running = false;
  } else {
    sw->startedAt = now;
    sw->running = true;
  }
}

// Display fields "MM:SS.cc"; minutes wrap at 100 as in the original.
typedef struct {
  uint8_t minutes, seconds, centis;
} StopwatchFields;

static inline StopwatchFields stopwatch_fields(uint32_t elapsedMs) {
  StopwatchFields f;
  uint32_t totalSeconds = elapsedMs / 1000UL;
  f.minutes = (uint8_t)(totalSeconds / 60UL % 100UL);
  f.seconds = (uint8_t)(totalSeconds % 60UL);
  f.centis = (uint8_t)(elapsedMs % 1000UL / 10UL);
  return f;
}
