# Kernel and scheduler design

## Cooperative, not preemptive

Mini-OS multitasks cooperatively. A task is an ordinary function that runs
to completion and returns. The scheduler regains control only when it
returns. There is no context switch, no per-task stack, no saved registers
and no memory protection.

Why cooperative on an Uno:

* **Memory.** A preemptive kernel needs a separate stack per task. With
  2 KB of SRAM, of which the display driver, I2C buffers and app state
  already take over 1 KB, even 128 bytes per task stack would not fit for
  six tasks. Cooperative tasks share one stack.
* **No locking.** A task cannot be interrupted by another task, so shared
  data (app state, the task table, the U8g2 page buffer) needs no mutexes.
  Only the encoder ISR runs asynchronously, and it shares a single 16-bit
  counter that is read with interrupts disabled.
* **Determinism and testability.** The same sequence of clock readings
  always gives the same schedule, which is what lets the unit tests run on
  simulated time.

The cost:

* **Latency is bounded by the longest task.** While the display task
  draws a frame (tens of ms), nothing else runs. Encoder movement is not
  lost (the ISR counts it), but its handling waits for the frame to end.
* **One misbehaving task stops everything.** A task that blocks or loops
  forever freezes the system. Tasks must do bounded work and keep their
  progress in static state, i.e. be written as state machines.
* **No priorities.** Round robin gives every ready task a turn. That is
  sufficient here because tasks are short; priorities were deliberately
  left out (see Limitations in the README).

## Task control block

```cpp
struct Task {            // 33 bytes on the AVR
  TaskFn fn;             // void (*)()
  const char* name;      // flash string
  uint32_t periodMs;     // 0 = every pass
  uint32_t nextRun;      // deadline while WAITING
  TaskState state;
  uint8_t flags;         // ESSENTIAL, ONESHOT
  uint8_t generation;    // for stale-id detection
  TaskStats stats;       // runs, lastUs, maxUs, totalUs, maxLateMs
};
```

The table is a fixed array of `MINIOS_TASK_CAPACITY` (default 8) entries
inside the `Scheduler` object: 290 bytes of static SRAM, no heap.

### Task identifiers

A `TaskId` is one byte: slot index in the low 4 bits, generation in the
high 4 bits. Every time a slot is reused the generation increments, so an
id kept after its task terminated no longer matches and is rejected with
`SCHED_INVALID_ID`. Without this, a stale id would silently control
whatever task later reused the slot. The generation wraps after 16 reuses
of the same slot, so this detects stale ids in practice but is not a hard
guarantee. `0xFF` is reserved as `INVALID_TASK`, which is why capacity is
limited to 15.

## States and transitions

```
             add(delay=0)            add(delay>0)
                  │                       │
                  ▼        deadline       ▼
   ┌────────► READY ◄──────────────── WAITING ◄─────────┐
   │              │ picked (round robin)   ▲             │
   │ period 0     ▼                        │ periodic    │ delay()
   └──────────  RUNNING ───────────────────┘             │
                  │  one-shot finished                   │
                  ▼                                      │
              TERMINATED ◄── terminate() ── any live state
                                                         │
   READY / WAITING / RUNNING ── suspend() ──► SUSPENDED ─┘ resume()
```

| From                  | Event                    | To                                       |
|-----------------------|--------------------------|------------------------------------------|
| (free slot)           | `addPeriodic/addOneShot` | READY, or WAITING if a start delay given |
| WAITING               | deadline reached         | READY                                    |
| READY                 | chosen by round robin    | RUNNING                                  |
| RUNNING               | returns, periodic        | WAITING (next deadline, see below)       |
| RUNNING               | returns, period 0        | READY                                    |
| RUNNING               | returns, one-shot        | TERMINATED                               |
| READY/WAITING/RUNNING | `suspend()`              | SUSPENDED (not for essential tasks)      |
| SUSPENDED             | `resume()`               | WAITING or READY (deadline policy below) |
| any live state        | `terminate()`            | TERMINATED (not for essential tasks)     |
| READY/WAITING/RUNNING | `delay(ms)`              | WAITING until now + ms                   |

Anything else returns `SCHED_BAD_STATE` and changes nothing. A task may
suspend, delay or terminate *itself* while RUNNING. The scheduler then keeps
the state the task chose instead of applying the normal end-of-run
transition.

## The scheduling algorithm

`Scheduler::runOnce()`:

1. Read `millis()`; close the CPU-utilisation window if 1 s has passed.
2. Move every WAITING task whose deadline has been reached to READY.
3. Starting at the slot *after* the one that ran last, find the first
   READY task (round robin), mark it RUNNING and call it, timing the call
   with `micros()`.
4. Apply the end-of-run transition and record statistics.

At most one task runs per call, and every ready task runs before any task
runs twice. `loop()` calls `runOnce()` continuously. A pass with nothing to
run returns immediately.

### Periodic deadlines

After a periodic task runs, its next deadline is `deadline + period`. A
task that runs 3 ms late therefore stays on its original grid, so lateness
does not accumulate into drift. If even `deadline + period` has already
passed (the task missed whole periods, typically because a display frame
took a long time), the missed runs are **skipped**. The grid is re-anchored
at `now + period` instead of running the task several times back to back.
(`timing::nextDeadline`, tested in `timing_tests.cpp`.)

### Suspend and resume

* A suspended task keeps its statistics and, for apps, all of its state:
  suspension only stops the scheduler from calling it.
* **Periodic task resumed:** missed runs are not replayed; the next run is
  one full period after the resume.
* **Period-0 task resumed:** READY immediately.
* **One-shot task resumed:** keeps its original deadline. If that has
  passed, it runs on the next pass.
* **Essential tasks** (`TASK_FLAG_ESSENTIAL`: input, app, display) refuse
  `suspend()` and `terminate()` with `SCHED_PROTECTED`. The kernel can
  still retime them (`setPeriod`, `delay`), which it does on app switches.

## Rollover-safe timing

`millis()` wraps after ~49.7 days and `micros()` after ~71.6 minutes.
All time arithmetic goes through `timing.h`:

* `elapsed(now, since) = now - since` in unsigned 32-bit arithmetic is
  correct across a wrap for intervals below 2^32 ticks.
* `reached(now, deadline) = (int32_t)(now - deadline) >= 0` is correct as
  long as `now` and `deadline` are within 2^31 ms (~24.8 days) of each
  other. A naive `now >= deadline` would fire a timer set just after the
  wrap ~49 days early; a unit test demonstrates exactly that case.

Tests cover deadlines just before, at and after `UINT32_MAX`, periodic and
one-shot tasks across the wrap, and `micros()` wrapping during a task.

## Statistics

| Field       | Meaning                                    | Overflow                               |
|-------------|--------------------------------------------|----------------------------------------|
| `runs`      | completed executions                       | 32-bit; ~248 days at 200 runs/s        |
| `lastUs`    | duration of the latest run                 | –                                      |
| `maxUs`     | longest run observed                       | –                                      |
| `totalUs`   | sum of run durations                       | wraps after 2^32 µs ≈ 71.6 min of CPU  |
| `maxLateMs` | worst `dispatch time − deadline`           | saturates at 65535                     |

**Precision.** On a 16 MHz Uno `micros()` has a resolution of 4 µs, so
durations are multiples of 4 µs and short tasks may read as 0 or 4 µs.
`maxLateMs` has 1 ms resolution because deadlines use `millis()`.

**Instrumentation overhead.** Each dispatch costs two extra `micros()`
calls (a few µs each) plus a handful of 32-bit additions and compares.
The timestamps bracket only the task function, so the task's own figures
exclude scheduler bookkeeping. That bookkeeping is reported separately as
*scheduler overhead* (`lastOverheadUs`/`maxOverheadUs`): the time of the
whole `runOnce()` pass minus the task's duration. It includes the `micros()`
calls themselves.

**Interrupts.** Time spent in interrupt handlers (encoder ISR, Timer0 for
`millis`, Timer2 for `tone`, TWI) while a task runs is counted as part of
that task.

### CPU utilisation estimate

The scheduler adds every task's duration into a busy counter and, once per
1000 ms window, publishes `busy_us / window_ms`, i.e. the per-mille
share of the window spent inside task functions. It is an **estimate**:

* it counts only task bodies, not scheduler passes or idle spinning;
* a task that straddles a window boundary is credited to the window it
  ends in, so a single 60 ms frame can make one window read high and the
  next low;
* interrupt time is attributed to whichever task was running.

It is not a hardware measurement: the AVR has no performance counters.

## Kernel tasks and app switching

`kernel::begin()` registers the three essential tasks and launches the
launcher (app 0). On every app switch, `AppManager` calls the kernel's hook
with the new app's `updatePeriodMs`. The kernel sets the `app` task's period
to that value (or 250 ms of no-op calls if the app has no `onUpdate`) and
schedules it to run on the next pass. Background apps receive no callbacks
and cost no CPU time; the clock and stopwatch keep time anyway because they
are computed from `millis()` timestamps.
