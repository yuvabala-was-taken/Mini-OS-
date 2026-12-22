// Fixed-capacity, cooperative, round-robin task scheduler.
//
// COOPERATIVE, NOT PREEMPTIVE: the scheduler only gets control back when a
// task function returns. There is no context switch, no per-task stack and
// no register saving. A task that loops forever freezes the whole system.
// Every task must therefore do a bounded amount of work per call and keep
// its progress in static variables (a state machine) instead of blocking
// in delay().
//
// The scheduler does not include any Arduino header. Time comes from two
// injected clock functions (milliseconds for deadlines, microseconds for
// execution statistics), so unit tests can drive it with simulated time.
//
// State transitions (anything not listed is rejected with SCHED_BAD_STATE):
//
//   add()      -> READY (no start delay) or WAITING (start delay)
//   WAITING    -> READY       deadline reached (checked on every runOnce)
//   READY      -> RUNNING     picked by round robin
//   RUNNING    -> WAITING     periodic task finished; next deadline set
//   RUNNING    -> READY       task with period 0 finished
//   RUNNING    -> TERMINATED  one-shot task finished
//   READY/WAITING/RUNNING -> SUSPENDED   suspend()  (not essential tasks)
//   SUSPENDED  -> WAITING/READY          resume()   (see resume() below)
//   any live state -> TERMINATED         terminate() (not essential tasks)
//   READY/WAITING/RUNNING -> WAITING     delay()
//
// A task may call suspend/terminate/delay on itself while RUNNING; the
// scheduler then keeps the state the task chose instead of applying the
// normal end-of-run transition.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "task.h"

typedef uint32_t (*ClockFn)(void);
#define CPU_WINDOW_MS (1000)

typedef struct {
  Task tasks_[MINIOS_TASK_CAPACITY];
  uint16_t usedMask_;  // bit i set once slot i has ever held a task
  ClockFn millis_;
  ClockFn micros_;
  uint8_t lastIndex_;
  TaskId current_;

  uint32_t windowStartMs_;
  uint32_t windowBusyUs_;
  uint16_t cpuPermille_;
  uint32_t lastOverheadUs_;
  uint32_t maxOverheadUs_;
} Scheduler;

// Length of the CPU utilisation observation window.

// Clears the task table. Both clocks must be non-null.
void scheduler_begin(Scheduler* self, ClockFn millisFn, ClockFn microsFn);

// Registers a task that runs every periodMs milliseconds, first after
// startDelayMs. periodMs == 0 means "every scheduler pass".
// Returns INVALID_TASK if fn is null or the table is full.
TaskId scheduler_addPeriodic(Scheduler* self, const char* name, TaskFn fn, uint32_t periodMs,
                   uint8_t flags, uint32_t startDelayMs);

// Registers a task that runs once after delayMs and then terminates.
TaskId scheduler_addOneShot(Scheduler* self, const char* name, TaskFn fn, uint32_t delayMs,
                  uint8_t flags);

SchedResult scheduler_suspend(Scheduler* self, TaskId id);

// Resumes a suspended task. Deadline policy:
//   * periodic task: missed runs are not replayed; the next run is one full
//     period after the resume (the grid is re-anchored at resume time).
//   * period 0 task: READY immediately.
//   * one-shot task: keeps its original deadline; if that has already
//     passed it runs on the next scheduler pass.
SchedResult scheduler_resume(Scheduler* self, TaskId id);

SchedResult scheduler_terminate(Scheduler* self, TaskId id);

// Puts the task to sleep for ms milliseconds without blocking anyone.
// When it wakes, a periodic task continues with its normal period.
SchedResult scheduler_delay(Scheduler* self, TaskId id, uint32_t ms);

// Changes the period of a live task. Does not move the current deadline;
// combine with delay(id, 0) to run soon with the new period.
SchedResult scheduler_setPeriod(Scheduler* self, TaskId id, uint32_t periodMs);

// Runs at most one ready task, chosen round robin after the task that ran
// last. Returns true if a task ran.
bool scheduler_runOnce(Scheduler* self);

// ---- Introspection (used by the system monitor and by tests) ----

static inline uint8_t scheduler_capacity(Scheduler* self) { (void)self; return MINIOS_TASK_CAPACITY; }
bool scheduler_isValid(Scheduler* self, TaskId id);
TaskState scheduler_stateOf(Scheduler* self, TaskId id);  // TASK_TERMINATED for invalid ids
static inline TaskId scheduler_current(Scheduler* self) { return self->current_; }  // INVALID_TASK outside tasks

// Slot-based access for listing every task, including terminated ones.
// Returns null for slots that have never been used.
const Task* scheduler_slot(Scheduler* self, uint8_t index);
TaskId scheduler_idOfSlot(Scheduler* self, uint8_t index);

uint8_t scheduler_registeredCount(Scheduler* self);  // slots holding a non-terminated task
uint8_t scheduler_activeCount(Scheduler* self);      // READY, RUNNING or WAITING

// Estimated share of time spent inside task functions during the last
// complete CPU_WINDOW_MS window, in tenths of a percent (0..1000).
static inline uint16_t scheduler_cpuPermille(Scheduler* self) { return self->cpuPermille_; }

// Scheduler bookkeeping time per runOnce() call, excluding the task body.
static inline uint32_t scheduler_lastOverheadUs(Scheduler* self) { return self->lastOverheadUs_; }
static inline uint32_t scheduler_maxOverheadUs(Scheduler* self) { return self->maxOverheadUs_; }
