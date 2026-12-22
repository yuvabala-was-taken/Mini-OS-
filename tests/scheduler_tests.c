#include <stdint.h>
#include <string.h>

#include "fake_clock.h"
#include "kernel/scheduler.h"
#include "test_harness.h"

// ------------------------------------------------------------------ helpers

static Scheduler sched;

// Execution trace: each fake task appends its letter.
static char trace[128];
static int traceLen = 0;
static void resetTrace(void) {
  traceLen = 0;
  trace[0] = '\0';
}
static void mark(char c) {
  if (traceLen < (int)sizeof(trace) - 1) {
    trace[traceLen++] = c;
    trace[traceLen] = '\0';
  }
}

static void taskA(void) { mark('A'); }
static void taskB(void) { mark('B'); }
static void taskC(void) { mark('C'); }
static void taskD(void) { mark('D'); }

static void fresh(uint32_t startMs) {
  setTime(startMs);
  scheduler_begin(&sched, millis, micros);
  resetTrace();
}

// Runs scheduler passes without advancing time.
static void passes(int n) {
  for (int i = 0; i < n; i++) scheduler_runOnce(&sched);
}

// Advances time one millisecond at a time, running every ready task at each
// step (like a fast main loop).
static void runFor(uint32_t ms) {
  for (uint32_t i = 0; i < ms; i++) {
    advanceMs(1);
    // Bounded: a task with period 0 is always ready, so "run until idle"
    // would never end. One pass per slot gives every ready task a turn.
    for (uint8_t p = 0; p < scheduler_capacity(&sched); p++) {
      if (!scheduler_runOnce(&sched)) break;
    }
  }
}

// ------------------------------------------------------------- registration

TEST(sched_register_returns_distinct_valid_ids) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  TaskId b = scheduler_addPeriodic(&sched, "b", taskB, 10, TASK_FLAG_NONE, 0);
  CHECK(a != INVALID_TASK);
  CHECK(b != INVALID_TASK);
  CHECK(a != b);
  CHECK(scheduler_isValid(&sched, a));
  CHECK(scheduler_isValid(&sched, b));
  CHECK_EQ(2, scheduler_registeredCount(&sched));
  CHECK_EQ(2, scheduler_activeCount(&sched));
}

TEST(sched_register_initial_state) {
  fresh(1000);
  TaskId now = scheduler_addPeriodic(&sched, "now", taskA, 10, TASK_FLAG_NONE, 0);
  TaskId later = scheduler_addPeriodic(&sched, "later", taskB, 10, TASK_FLAG_NONE, 50);
  CHECK_EQ(TASK_READY, scheduler_stateOf(&sched, now));
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, later));
}

TEST(sched_register_rejects_null_function) {
  fresh(1000);
  CHECK_EQ(INVALID_TASK, scheduler_addPeriodic(&sched, "null", NULL, 10, TASK_FLAG_NONE, 0));
  CHECK_EQ(0, scheduler_registeredCount(&sched));
}

TEST(sched_table_full_returns_invalid) {
  fresh(1000);
  for (uint8_t i = 0; i < scheduler_capacity(&sched); i++)
    CHECK(scheduler_addPeriodic(&sched, "t", taskA, 10, TASK_FLAG_NONE, 0) != INVALID_TASK);
  CHECK_EQ(INVALID_TASK, scheduler_addPeriodic(&sched, "overflow", taskB, 10, TASK_FLAG_NONE, 0));
  CHECK_EQ(INVALID_TASK, scheduler_addOneShot(&sched, "overflow", taskB, 0, TASK_FLAG_NONE));
  CHECK_EQ(scheduler_capacity(&sched), scheduler_registeredCount(&sched));
  // The existing tasks are unaffected.
  passes(scheduler_capacity(&sched));
  CHECK_EQ((int)scheduler_capacity(&sched), traceLen);
}

TEST(sched_terminated_slot_is_reused_with_new_generation) {
  fresh(1000);
  TaskId ids[MINIOS_TASK_CAPACITY];
  for (uint8_t i = 0; i < scheduler_capacity(&sched); i++) ids[i] = scheduler_addPeriodic(&sched, "t", taskA, 10, TASK_FLAG_NONE, 0);
  CHECK_EQ(SCHED_OK, scheduler_terminate(&sched, ids[3]));
  TaskId reused = scheduler_addPeriodic(&sched, "new", taskB, 10, TASK_FLAG_NONE, 0);
  CHECK(reused != INVALID_TASK);
  CHECK_EQ(taskSlotOf(ids[3]), taskSlotOf(reused));
  CHECK(reused != ids[3]);
  // The stale id must not control the new task.
  CHECK(!scheduler_isValid(&sched, ids[3]));
  CHECK_EQ(SCHED_INVALID_ID, scheduler_suspend(&sched, ids[3]));
  CHECK_EQ(TASK_READY, scheduler_stateOf(&sched, reused));
}

// ------------------------------------------------------------- invalid ids

TEST(sched_invalid_ids_are_rejected_everywhere) {
  fresh(1000);
  TaskId real = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  TaskId neverUsed = makeTaskId(5, 0);
  TaskId wrongGeneration = makeTaskId(taskSlotOf(real), 7);
  TaskId outOfRange = makeTaskId(14, 0);
  TaskId bad[] = {INVALID_TASK, neverUsed, wrongGeneration, outOfRange};
  for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
    TaskId id = bad[i];
    CHECK(!scheduler_isValid(&sched, id));
    CHECK_EQ(TASK_TERMINATED, scheduler_stateOf(&sched, id));
    CHECK_EQ(SCHED_INVALID_ID, scheduler_suspend(&sched, id));
    CHECK_EQ(SCHED_INVALID_ID, scheduler_resume(&sched, id));
    CHECK_EQ(SCHED_INVALID_ID, scheduler_terminate(&sched, id));
    CHECK_EQ(SCHED_INVALID_ID, scheduler_delay(&sched, id, 5));
    CHECK_EQ(SCHED_INVALID_ID, scheduler_setPeriod(&sched, id, 5));
  }
  CHECK(scheduler_isValid(&sched, real));
}

TEST(sched_terminated_id_is_invalid) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  CHECK_EQ(SCHED_OK, scheduler_terminate(&sched, a));
  CHECK_EQ(SCHED_INVALID_ID, scheduler_terminate(&sched, a));
  CHECK_EQ(SCHED_INVALID_ID, scheduler_resume(&sched, a));
}

// -------------------------------------------------------------- round robin

TEST(sched_round_robin_order) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "b", taskB, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "c", taskC, 0, TASK_FLAG_NONE, 0);
  passes(7);
  CHECK(strcmp("ABCABCA", trace) == 0);
}

TEST(sched_runs_one_task_per_pass) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "b", taskB, 0, TASK_FLAG_NONE, 0);
  CHECK(scheduler_runOnce(&sched));
  CHECK_EQ(1, traceLen);
}

TEST(sched_round_robin_skips_non_ready_tasks) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  TaskId b = scheduler_addPeriodic(&sched, "b", taskB, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "c", taskC, 0, TASK_FLAG_NONE, 0);
  scheduler_suspend(&sched, b);
  passes(4);
  CHECK(strcmp("ACAC", trace) == 0);
}

TEST(sched_round_robin_fairness_with_new_task) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "b", taskB, 0, TASK_FLAG_NONE, 0);
  passes(1);  // A
  scheduler_addPeriodic(&sched, "c", taskC, 0, TASK_FLAG_NONE, 0);
  passes(4);  // B C A B
  CHECK(strcmp("ABCAB", trace) == 0);
}

TEST(sched_idle_pass_returns_false) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 5);
  CHECK(!scheduler_runOnce(&sched));
  CHECK_EQ(0, traceLen);
}

// ------------------------------------------------------------ periodic tasks

TEST(sched_periodic_task_runs_at_its_period) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  passes(1);  // first run immediately at t=0
  CHECK_EQ(1, traceLen);
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, a));
  runFor(9);
  CHECK_EQ(1, traceLen);  // t=9: not yet
  runFor(1);
  CHECK_EQ(2, traceLen);  // t=10
  runFor(95);
  CHECK_EQ(11, traceLen);  // runs at 0,10,...,100
}

TEST(sched_two_periodic_tasks_interleave) {
  fresh(0);
  scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "b", taskB, 25, TASK_FLAG_NONE, 0);
  while (scheduler_runOnce(&sched)) {
  }
  runFor(50);
  // A at 0,10,20,30,40,50 = 6 runs; B at 0,25,50 = 3 runs.
  int as = 0, bs = 0;
  for (int i = 0; i < traceLen; i++) if (trace[i] == 'A') as++; else bs++;
  CHECK_EQ(6, as);
  CHECK_EQ(3, bs);
}

TEST(sched_periodic_keeps_phase_after_late_run) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 10);
  setTime(13);  // ran 3 ms late
  passes(1);
  CHECK_EQ(1, traceLen);
  CHECK_EQ(20u, scheduler_slot(&sched, taskSlotOf(a))->nextRun);  // grid kept: 10, 20, 30
  CHECK_EQ(3, scheduler_slot(&sched, taskSlotOf(a))->stats.maxLateMs);
}

TEST(sched_periodic_after_long_delay_does_not_burst) {
  fresh(0);
  scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  passes(1);  // t=0
  setTime(55);  // missed 10..50 (e.g. a long display frame)
  passes(5);
  CHECK_EQ(2, traceLen);  // one catch-up run, not five
  runFor(9);              // t=64
  CHECK_EQ(2, traceLen);
  runFor(1);  // t=65: re-anchored grid 55 + 10
  CHECK_EQ(3, traceLen);
}

TEST(sched_period_zero_runs_every_pass) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  passes(5);
  CHECK_EQ(5, traceLen);
  CHECK_EQ(TASK_READY, scheduler_stateOf(&sched, a));
}

TEST(sched_set_period) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 100, TASK_FLAG_NONE, 0);
  passes(1);
  CHECK_EQ(SCHED_OK, scheduler_setPeriod(&sched, a, 5));
  CHECK_EQ(SCHED_OK, scheduler_delay(&sched, a, 0));
  passes(1);
  CHECK_EQ(2, traceLen);
  runFor(5);
  CHECK_EQ(3, traceLen);
}

// ---------------------------------------------------------- one-shot tasks

TEST(sched_one_shot_runs_once_after_delay) {
  fresh(0);
  TaskId a = scheduler_addOneShot(&sched, "once", taskA, 20, TASK_FLAG_NONE);
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, a));
  runFor(19);
  CHECK_EQ(0, traceLen);
  runFor(1);
  CHECK_EQ(1, traceLen);
  CHECK(!scheduler_isValid(&sched, a));
  CHECK_EQ(TASK_TERMINATED, scheduler_slot(&sched, taskSlotOf(a))->state);
  runFor(100);
  CHECK_EQ(1, traceLen);
}

TEST(sched_one_shot_without_delay_runs_on_next_pass) {
  fresh(1000);
  scheduler_addOneShot(&sched, "once", taskA, 0, TASK_FLAG_NONE);
  passes(3);
  CHECK(strcmp("A", trace) == 0);
}

TEST(sched_one_shot_cannot_get_a_period) {
  fresh(1000);
  TaskId a = scheduler_addOneShot(&sched, "once", taskA, 10, TASK_FLAG_NONE);
  CHECK_EQ(SCHED_BAD_STATE, scheduler_setPeriod(&sched, a, 5));
}

TEST(sched_one_shot_slot_is_reusable) {
  fresh(1000);
  for (uint8_t i = 0; i < scheduler_capacity(&sched); i++) scheduler_addOneShot(&sched, "o", taskA, 0, TASK_FLAG_NONE);
  CHECK_EQ(INVALID_TASK, scheduler_addOneShot(&sched, "full", taskB, 0, TASK_FLAG_NONE));
  passes(scheduler_capacity(&sched));
  CHECK(scheduler_addOneShot(&sched, "again", taskB, 0, TASK_FLAG_NONE) != INVALID_TASK);
}

// ------------------------------------------------------------ delayed tasks

TEST(sched_start_delay) {
  fresh(0);
  scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 30);
  runFor(29);
  CHECK_EQ(0, traceLen);
  runFor(1);
  CHECK_EQ(1, traceLen);
  runFor(10);
  CHECK_EQ(2, traceLen);
}

TEST(sched_delay_api_postpones_task) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  CHECK_EQ(SCHED_OK, scheduler_delay(&sched, a, 15));
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, a));
  runFor(14);
  CHECK_EQ(0, traceLen);
  runFor(1);
  CHECK(traceLen >= 1);
}

static TaskId selfId = INVALID_TASK;
static void selfDelayingTask(void) {
  mark('S');
  scheduler_delay(&sched, selfId, 50);  // "sleep" for 50 ms without blocking anyone
}

TEST(sched_task_can_delay_itself) {
  fresh(0);
  selfId = scheduler_addPeriodic(&sched, "self", selfDelayingTask, 0, TASK_FLAG_NONE, 0);
  scheduler_addPeriodic(&sched, "b", taskB, 0, TASK_FLAG_NONE, 0);
  passes(4);  // S B B B
  CHECK(strcmp("SBBB", trace) == 0);
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, selfId));
  advanceMs(50);
  passes(2);
  CHECK(strchr(trace + 4, 'S') != NULL);
}

// ------------------------------------------------- suspension and resumption

TEST(sched_suspended_task_does_not_run) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  CHECK_EQ(SCHED_OK, scheduler_suspend(&sched, a));
  CHECK_EQ(TASK_SUSPENDED, scheduler_stateOf(&sched, a));
  runFor(100);
  CHECK_EQ(0, traceLen);
  CHECK_EQ(1, scheduler_registeredCount(&sched));
  CHECK_EQ(0, scheduler_activeCount(&sched));
}

TEST(sched_resume_reanchors_periodic_deadline) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  passes(1);  // t=0
  scheduler_suspend(&sched, a);
  runFor(95);  // t=95, nine runs missed
  CHECK_EQ(1, traceLen);
  CHECK_EQ(SCHED_OK, scheduler_resume(&sched, a));
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, a));
  runFor(9);  // t=104
  CHECK_EQ(1, traceLen);  // missed runs are not replayed
  runFor(1);  // t=105 = resume + period
  CHECK_EQ(2, traceLen);
}

TEST(sched_resume_period_zero_task_is_ready) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 0, TASK_FLAG_NONE, 0);
  scheduler_suspend(&sched, a);
  scheduler_resume(&sched, a);
  CHECK_EQ(TASK_READY, scheduler_stateOf(&sched, a));
}

TEST(sched_resume_one_shot_keeps_deadline) {
  fresh(0);
  TaskId a = scheduler_addOneShot(&sched, "once", taskA, 30, TASK_FLAG_NONE);
  scheduler_suspend(&sched, a);
  runFor(10);
  scheduler_resume(&sched, a);
  runFor(19);  // t=29
  CHECK_EQ(0, traceLen);
  runFor(1);  // t=30, the original deadline
  CHECK_EQ(1, traceLen);
}

TEST(sched_resume_overdue_one_shot_runs_next_pass) {
  fresh(0);
  TaskId a = scheduler_addOneShot(&sched, "once", taskA, 10, TASK_FLAG_NONE);
  scheduler_suspend(&sched, a);
  runFor(50);
  scheduler_resume(&sched, a);
  passes(1);
  CHECK_EQ(1, traceLen);
}

TEST(sched_bad_state_transitions) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  CHECK_EQ(SCHED_BAD_STATE, scheduler_resume(&sched, a));  // not suspended
  CHECK_EQ(SCHED_OK, scheduler_suspend(&sched, a));
  CHECK_EQ(SCHED_BAD_STATE, scheduler_suspend(&sched, a));     // already suspended
  CHECK_EQ(SCHED_BAD_STATE, scheduler_delay(&sched, a, 10));   // would silently wake it
  CHECK_EQ(SCHED_OK, scheduler_terminate(&sched, a));          // terminate from suspended
}

TEST(sched_suspend_preserves_stats) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  runFor(30);
  uint32_t runs = scheduler_slot(&sched, taskSlotOf(a))->stats.runs;
  scheduler_suspend(&sched, a);
  scheduler_resume(&sched, a);
  CHECK_EQ(runs, scheduler_slot(&sched, taskSlotOf(a))->stats.runs);
}

// --------------------------------------------------------- essential tasks

TEST(sched_essential_task_is_protected) {
  fresh(1000);
  TaskId e = scheduler_addPeriodic(&sched, "kernel", taskA, 0, TASK_FLAG_ESSENTIAL, 0);
  CHECK_EQ(SCHED_PROTECTED, scheduler_suspend(&sched, e));
  CHECK_EQ(SCHED_PROTECTED, scheduler_terminate(&sched, e));
  CHECK_EQ(TASK_READY, scheduler_stateOf(&sched, e));
  passes(1);
  CHECK_EQ(1, traceLen);
}

TEST(sched_essential_task_can_still_be_retimed) {
  fresh(1000);
  TaskId e = scheduler_addPeriodic(&sched, "kernel", taskA, 10, TASK_FLAG_ESSENTIAL, 0);
  CHECK_EQ(SCHED_OK, scheduler_setPeriod(&sched, e, 20));
  CHECK_EQ(SCHED_OK, scheduler_delay(&sched, e, 0));
}

// ---------------------------------------------------------- state machine

static TaskState observedState = TASK_TERMINATED;
static TaskId observedCurrent = INVALID_TASK;
static void observingTask(void) {
  observedCurrent = scheduler_current(&sched);
  observedState = scheduler_stateOf(&sched, observedCurrent);
}

TEST(sched_task_is_running_while_executing) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "obs", observingTask, 10, TASK_FLAG_NONE, 0);
  passes(1);
  CHECK_EQ(a, observedCurrent);
  CHECK_EQ(TASK_RUNNING, observedState);
  CHECK_EQ(INVALID_TASK, scheduler_current(&sched));
  CHECK_EQ(TASK_WAITING, scheduler_stateOf(&sched, a));
}

static void selfSuspendingTask(void) {
  mark('X');
  scheduler_suspend(&sched, scheduler_current(&sched));
}

TEST(sched_task_can_suspend_itself) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "x", selfSuspendingTask, 0, TASK_FLAG_NONE, 0);
  passes(3);
  CHECK(strcmp("X", trace) == 0);
  CHECK_EQ(TASK_SUSPENDED, scheduler_stateOf(&sched, a));
}

static void selfTerminatingTask(void) {
  mark('T');
  scheduler_terminate(&sched, scheduler_current(&sched));
}

TEST(sched_task_can_terminate_itself) {
  fresh(1000);
  TaskId a = scheduler_addPeriodic(&sched, "t", selfTerminatingTask, 0, TASK_FLAG_NONE, 0);
  passes(3);
  CHECK(strcmp("T", trace) == 0);
  CHECK(!scheduler_isValid(&sched, a));
}

static TaskId victim = INVALID_TASK;
static void killerTask(void) {
  mark('K');
  scheduler_terminate(&sched, victim);
}

TEST(sched_task_can_terminate_another) {
  fresh(1000);
  scheduler_addPeriodic(&sched, "k", killerTask, 0, TASK_FLAG_NONE, 0);
  victim = scheduler_addPeriodic(&sched, "v", taskD, 0, TASK_FLAG_NONE, 0);
  passes(3);  // K then D would run, but it was killed
  CHECK(strcmp("KK", trace) == 0 || strcmp("KKK", trace) == 0);
  CHECK(!scheduler_isValid(&sched, victim));
}

// ------------------------------------------------------------- statistics

static void slowTask(void) {
  burnUs(300);
}
static uint32_t variableCost = 0;
static void variableTask(void) {
  burnUs(variableCost);
}

TEST(sched_stats_count_and_time) {
  fresh(0);
  TaskId a = scheduler_addPeriodic(&sched, "v", variableTask, 0, TASK_FLAG_NONE, 0);
  variableCost = 100;
  passes(1);
  variableCost = 400;
  passes(1);
  variableCost = 250;
  passes(1);
  const TaskStats s = scheduler_slot(&sched, taskSlotOf(a))->stats;
  CHECK_EQ(3u, s.runs);
  CHECK_EQ(250u, s.lastUs);
  CHECK_EQ(400u, s.maxUs);
  CHECK_EQ(750u, s.totalUs);
}

TEST(sched_stats_survive_micros_rollover) {
  fresh(0);
  nowUs = UINT32_MAX - 100;  // micros wraps during the task
  TaskId a = scheduler_addPeriodic(&sched, "slow", slowTask, 0, TASK_FLAG_NONE, 0);
  passes(1);
  CHECK_EQ(300u, scheduler_slot(&sched, taskSlotOf(a))->stats.lastUs);
}

TEST(sched_cpu_estimate) {
  fresh(0);
  // 300 us of work every 10 ms = 3.0 % = 30 permille.
  scheduler_addPeriodic(&sched, "slow", slowTask, 10, TASK_FLAG_NONE, 0);
  runFor(CPU_WINDOW_MS + 5);
  CHECK_EQ(30, scheduler_cpuPermille(&sched));
}

TEST(sched_cpu_estimate_idle_is_zero) {
  fresh(0);
  runFor(2000);
  CHECK_EQ(0, scheduler_cpuPermille(&sched));
}

TEST(sched_overhead_is_measured_separately_from_task) {
  fresh(0);
  scheduler_addPeriodic(&sched, "slow", slowTask, 0, TASK_FLAG_NONE, 0);
  passes(1);
  // The fake clocks do not advance during bookkeeping, so all 300 us belong
  // to the task and none to the scheduler.
  CHECK_EQ(0u, scheduler_lastOverheadUs(&sched));
}

// ------------------------------------------------------- timer rollover

TEST(sched_periodic_task_across_millis_rollover) {
  fresh(UINT32_MAX - 24u);  // 25 ms before millis() wraps
  scheduler_addPeriodic(&sched, "a", taskA, 10, TASK_FLAG_NONE, 0);
  passes(1);  // runs at -25
  runFor(60);  // crosses the wrap; due at -15, -5, +5, +15, +25, +35
  CHECK_EQ(7, traceLen);
}

TEST(sched_delayed_task_across_millis_rollover) {
  fresh(UINT32_MAX - 4u);
  scheduler_addOneShot(&sched, "once", taskA, 10, TASK_FLAG_NONE);  // deadline = 5 after the wrap
  runFor(9);
  CHECK_EQ(0, traceLen);
  runFor(1);
  CHECK_EQ(1, traceLen);
}
