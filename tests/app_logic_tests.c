// Regression tests for the hardware-independent parts of the original apps.
#include <stdint.h>

#include "apps/calculator/calc_logic.h"
#include "apps/clock/clock_logic.h"
#include "apps/notes/notes_logic.h"
#include "apps/stopwatch/stopwatch_logic.h"
#include "test_harness.h"

// --------------------------------------------------------------- calculator

TEST(calc_operations_match_original) {
  CHECK_EQ(7, calc_apply(3, CALC_ADD, 4));
  CHECK_EQ(-1, calc_apply(3, CALC_SUB, 4));
  CHECK_EQ(12, calc_apply(3, CALC_MUL, 4));
  CHECK_EQ(2, calc_apply(9, CALC_DIV, 4));    // truncating integer division
  CHECK_EQ(-2, calc_apply(-9, CALC_DIV, 4));  // toward zero
}

TEST(calc_division_by_zero_is_zero) {
  CHECK_EQ(0, calc_apply(5, CALC_DIV, 0));
  CHECK_EQ(0, calc_apply(0, CALC_DIV, 0));
}

TEST(calc_overflow_wraps_without_crashing) {
  CHECK_EQ(INT32_MIN, calc_apply(INT32_MAX, CALC_ADD, 1));
  CHECK_EQ(INT32_MIN, calc_apply(INT32_MIN, CALC_DIV, -1));
}

TEST(calc_operator_selection_wraps) {
  CHECK_EQ(CALC_SUB, calc_nextOp(CALC_ADD, 1));
  CHECK_EQ(CALC_DIV, calc_nextOp(CALC_ADD, -1));
  CHECK_EQ(CALC_ADD, calc_nextOp(CALC_DIV, 1));
}

// -------------------------------------------------------------------- clock

TEST(clock_counts_from_base) {
  CHECK_EQ(0u, clock_secondOfDay(0, 1000, 1000));
  CHECK_EQ(0u, clock_secondOfDay(0, 1000, 1999));
  CHECK_EQ(1u, clock_secondOfDay(0, 1000, 2000));
  ClockTime t = clock_split(clock_secondOfDay(0, 0, 3723000UL));  // 1h 2m 3s
  CHECK_EQ(1, t.h);
  CHECK_EQ(2, t.m);
  CHECK_EQ(3, t.s);
}

TEST(clock_offset_and_day_wrap) {
  int32_t offset = 0;
  for (int i = 0; i < 24 * 60 - 1; i++) offset = clock_adjust(offset, 1);  // 23:59
  ClockTime t = clock_split(clock_secondOfDay(offset, 0, 60000UL));  // +1 min
  CHECK_EQ(0, t.h);
  CHECK_EQ(0, t.m);
}

TEST(clock_setting_below_midnight_wraps_to_2359) {
  int32_t offset = clock_adjust(0, -1);
  ClockTime t = clock_split(clock_secondOfDay(offset, 0, 0));
  CHECK_EQ(23, t.h);
  CHECK_EQ(59, t.m);
  CHECK_EQ(0, t.s);
}

TEST(clock_survives_millis_rollover) {
  uint32_t base = UINT32_MAX - 499u;  // opened 0.5 s before the wrap
  CHECK_EQ(1u, clock_secondOfDay(0, base, 500u));     // 1.0 s later
  CHECK_EQ(10u, clock_secondOfDay(0, base, 9500u));   // 10.0 s later
}

TEST(clock_offset_stays_bounded) {
  int32_t offset = 0;
  for (int i = 0; i < 100000; i++) offset = clock_adjust(offset, 1);
  CHECK(offset < SECONDS_PER_DAY && offset > -SECONDS_PER_DAY);
}

// ---------------------------------------------------------------- stopwatch

TEST(stopwatch_start_pause_resume) {
  Stopwatch sw;
  stopwatch_reset(&sw, 1000);
  CHECK_EQ(0u, stopwatch_elapsed(&sw, 5000));  // not started
  stopwatch_toggle(&sw, 1000);                  // start
  CHECK_EQ(2500u, stopwatch_elapsed(&sw, 3500));
  stopwatch_toggle(&sw, 3500);  // pause
  CHECK_EQ(2500u, stopwatch_elapsed(&sw, 9999));
  stopwatch_toggle(&sw, 10000);  // resume
  CHECK_EQ(3000u, stopwatch_elapsed(&sw, 10500));
}

TEST(stopwatch_keeps_counting_in_background) {
  // No update calls at all between start and the next look: the time is
  // derived from timestamps, so an app in the background loses nothing.
  Stopwatch sw;
  stopwatch_reset(&sw, 0);
  stopwatch_toggle(&sw, 0);
  CHECK_EQ(600000u, stopwatch_elapsed(&sw, 600000));
}

TEST(stopwatch_across_millis_rollover) {
  Stopwatch sw;
  stopwatch_reset(&sw, 0);
  stopwatch_toggle(&sw, UINT32_MAX - 999u);
  CHECK_EQ(3000u, stopwatch_elapsed(&sw, 2000u));
}

TEST(stopwatch_reset_clears_time) {
  Stopwatch sw;
  stopwatch_reset(&sw, 0);
  stopwatch_toggle(&sw, 0);
  stopwatch_toggle(&sw, 4000);
  stopwatch_reset(&sw, 5000);
  CHECK_EQ(0u, stopwatch_elapsed(&sw, 8000));
  CHECK(!sw.running);
}

TEST(stopwatch_display_fields) {
  StopwatchFields f = stopwatch_fields(83456);  // 1:23.45
  CHECK_EQ(1, f.minutes);
  CHECK_EQ(23, f.seconds);
  CHECK_EQ(45, f.centis);
  f = stopwatch_fields(100UL * 60UL * 1000UL + 1000UL);  // minutes wrap at 100
  CHECK_EQ(0, f.minutes);
  CHECK_EQ(1, f.seconds);
}

// -------------------------------------------------------------------- notes

TEST(notes_cycle_forward_and_back) {
  CHECK_EQ('A', notes_cycle(' ', 1));
  CHECK_EQ('B', notes_cycle('A', 1));
  CHECK_EQ(' ', notes_cycle('A', -1));
}

TEST(notes_cycle_wraps) {
  CHECK_EQ(':', notes_cycle(' ', -1));
  CHECK_EQ(' ', notes_cycle(':', 1));
}

TEST(notes_unknown_char_treated_as_space) {
  CHECK_EQ('A', notes_cycle('#', 1));
}

TEST(notes_eeprom_blank_cells_are_spaces) {
  CHECK_EQ(' ', notes_fromEeprom(0xFF));
  CHECK_EQ(' ', notes_fromEeprom(0x00));
  CHECK_EQ('h', notes_fromEeprom('h'));
}

TEST(notes_charset_size) {
  CHECK_EQ(70, NOTE_CHARSET_LEN);
  CHECK_EQ(64, NOTE_MAX);
}
