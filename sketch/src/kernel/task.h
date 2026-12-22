// Task control block and task-related types for the cooperative scheduler.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#ifndef MINIOS_TASK_CAPACITY
#define MINIOS_TASK_CAPACITY 8
#endif

// A task is a plain function. It must do a small amount of work and return:
// the scheduler cannot interrupt it (cooperative multitasking).
typedef void (*TaskFn)(void);

// Task identifiers encode the table slot (low 4 bits) and a generation
// counter (high 4 bits) that increments every time a slot is reused. A stale
// identifier kept after its task terminated therefore does not silently
// refer to whichever task later reuses the slot: the generation no longer
// matches and the call is rejected as SCHED_INVALID_ID.
typedef uint8_t TaskId;
#define INVALID_TASK (0xFF)

_Static_assert(MINIOS_TASK_CAPACITY >= 1 && MINIOS_TASK_CAPACITY <= 15,
              "slot index must fit in 4 bits and must not collide with INVALID_TASK");

typedef uint8_t TaskState;
enum {
  TASK_READY,       // runnable; picked in round-robin order
  TASK_RUNNING,     // its function is executing right now
  TASK_WAITING,     // sleeping until nextRun (periodic or delayed)
  TASK_SUSPENDED,   // parked by suspend(); not run until resume()
  TASK_TERMINATED,  // finished or killed; slot may be reused
};

typedef uint8_t TaskFlags;
enum {
  TASK_FLAG_NONE = 0,
  TASK_FLAG_ESSENTIAL = 1 << 0,  // cannot be suspended or terminated via the API
  TASK_FLAG_ONESHOT = 1 << 1,    // runs once, then terminates
};

typedef uint8_t SchedResult;
enum {
  SCHED_OK,
  SCHED_INVALID_ID,  // out of range, never used, or stale generation
  SCHED_PROTECTED,   // essential task
  SCHED_BAD_STATE,   // transition not allowed from the current state
};

// Lightweight per-task statistics (see docs/scheduler.md for precision).
typedef struct {
  uint32_t runs;       // completed executions (wraps after 2^32)
  uint32_t lastUs;     // duration of the most recent execution
  uint32_t maxUs;      // longest execution observed
  uint32_t totalUs;    // sum of execution time; wraps after ~71.6 min of CPU time
  uint16_t maxLateMs;  // worst observed dispatch lateness (now - deadline)
} TaskStats;

typedef struct {
  TaskFn fn;
  const char* name;  // in flash on the AVR (OS_STR / PSTR)
  uint32_t periodMs;  // 0 = runs on every scheduler pass while READY
  uint32_t nextRun;   // deadline in ms, meaningful while WAITING
  TaskState state;
  uint8_t flags;
  uint8_t generation;
  TaskStats stats;
} Task;

static inline uint8_t taskSlotOf(TaskId id) {
  return id & 0x0F;
}

static inline TaskId makeTaskId(uint8_t slot, uint8_t generation) {
  return (TaskId)(((generation & 0x0F) << 4) | (slot & 0x0F));
}
