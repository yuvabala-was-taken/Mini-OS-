#include <stdint.h>

#include "kernel/timing.h"
#include "test_harness.h"


TEST(timing_elapsed_normal) {
  CHECK_EQ(0u, timing_elapsed(1000, 1000));
  CHECK_EQ(250u, timing_elapsed(1250, 1000));
}

TEST(timing_elapsed_across_rollover) {
  // since = 10 ticks before the wrap, now = 5 ticks after it.
  CHECK_EQ(15u, timing_elapsed(5u, UINT32_MAX - 9u));
  CHECK_EQ(1u, timing_elapsed(0u, UINT32_MAX));
}

TEST(timing_reached_normal) {
  CHECK(!timing_reached(999, 1000));
  CHECK(timing_reached(1000, 1000));
  CHECK(timing_reached(1001, 1000));
}

TEST(timing_reached_near_uint32_max) {
  uint32_t deadline = UINT32_MAX - 2u;
  CHECK(!timing_reached(UINT32_MAX - 3u, deadline));
  CHECK(timing_reached(UINT32_MAX - 2u, deadline));
  CHECK(timing_reached(UINT32_MAX, deadline));
  // now has wrapped past zero; the deadline (before the wrap) has passed.
  CHECK(timing_reached(4u, deadline));
}

TEST(timing_reached_deadline_after_rollover) {
  // Deadline lies just after the wrap, now just before it: not yet reached.
  uint32_t deadline = 3u;
  CHECK(!timing_reached(UINT32_MAX - 1u, deadline));
  CHECK(!timing_reached(UINT32_MAX, deadline));
  CHECK(!timing_reached(2u, deadline));
  CHECK(timing_reached(3u, deadline));
}

TEST(timing_reached_naive_comparison_would_fail) {
  // A naive `now >= deadline` says "reached" here, which would fire a timer
  // ~49 days early. The signed-difference test gets it right.
  uint32_t deadline = 10u;  // after the wrap
  uint32_t now = UINT32_MAX - 5u;
  CHECK(now >= deadline);
  CHECK(!timing_reached(now, deadline));
}

TEST(timing_next_deadline_keeps_phase_when_slightly_late) {
  // Due at 100, ran at 103: the next run stays on the 10 ms grid.
  CHECK_EQ(110u, timing_nextDeadline(100, 10, 103));
}

TEST(timing_next_deadline_skips_missed_periods) {
  // Due at 100 but ran at 135: 110, 120 and 130 were missed. They are not
  // replayed; the grid restarts one period after now.
  CHECK_EQ(145u, timing_nextDeadline(100, 10, 135));
}

TEST(timing_next_deadline_exactly_one_period_late) {
  // now == deadline + period: that slot is already due, so re-anchor.
  CHECK_EQ(120u, timing_nextDeadline(100, 10, 110));
}

TEST(timing_next_deadline_across_rollover) {
  uint32_t deadline = UINT32_MAX - 4u;
  CHECK_EQ(5u, timing_nextDeadline(deadline, 10, UINT32_MAX - 2u));
  // Very late across the wrap: re-anchored after now.
  CHECK_EQ(30u, timing_nextDeadline(deadline, 10, 20u));
}
