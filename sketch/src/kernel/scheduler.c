#include "scheduler.h"

#include "timing.h"

void scheduler_begin(Scheduler* self, ClockFn millisFn, ClockFn microsFn) {
  self->millis_ = millisFn;
  self->micros_ = microsFn;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    self->tasks_[i] = (Task){0};
    self->tasks_[i].state = TASK_TERMINATED;
  }
  self->usedMask_ = 0;
  self->lastIndex_ = MINIOS_TASK_CAPACITY - 1;
  self->current_ = INVALID_TASK;
  self->windowStartMs_ = self->millis_();
  self->windowBusyUs_ = 0;
  self->cpuPermille_ = 0;
  self->lastOverheadUs_ = 0;
  self->maxOverheadUs_ = 0;
}

// ---------------------------------------------------------------- lookup

static Task* scheduler_lookup(Scheduler* self, TaskId id) {
  if (id == INVALID_TASK) return NULL;
  uint8_t index = taskSlotOf(id);
  if (index >= MINIOS_TASK_CAPACITY) return NULL;
  if (!(self->usedMask_ & (1u << index))) return NULL;
  Task* t = &self->tasks_[index];
  if (makeTaskId(index, t->generation) != id) return NULL;  // stale id
  if (t->state == TASK_TERMINATED) return NULL;
  return t;
}

bool scheduler_isValid(Scheduler* self, TaskId id) {
  return scheduler_lookup(self, id) != NULL;
}

TaskState scheduler_stateOf(Scheduler* self, TaskId id) {
  const Task* t = scheduler_lookup(self, id);
  return t ? t->state : TASK_TERMINATED;
}

const Task* scheduler_slot(Scheduler* self, uint8_t index) {
  if (index >= MINIOS_TASK_CAPACITY || !(self->usedMask_ & (1u << index))) return NULL;
  return &self->tasks_[index];
}

TaskId scheduler_idOfSlot(Scheduler* self, uint8_t index) {
  const Task* t = scheduler_slot(self, index);
  return t ? makeTaskId(index, t->generation) : INVALID_TASK;
}

uint8_t scheduler_registeredCount(Scheduler* self) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++)
    if (scheduler_slot(self, i) && self->tasks_[i].state != TASK_TERMINATED) n++;
  return n;
}

uint8_t scheduler_activeCount(Scheduler* self) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    if (!scheduler_slot(self, i)) continue;
    TaskState s = self->tasks_[i].state;
    if (s == TASK_READY || s == TASK_RUNNING || s == TASK_WAITING) n++;
  }
  return n;
}

// ---------------------------------------------------------- registration

static TaskId scheduler_add(Scheduler* self, const char* name, TaskFn fn, uint32_t periodMs, uint8_t flags,
                      uint32_t startDelayMs) {
  if (fn == NULL) return INVALID_TASK;

  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    Task* t = &self->tasks_[i];
    bool used = self->usedMask_ & (1u << i);
    if (used && t->state != TASK_TERMINATED) continue;

    // Reusing a slot bumps the generation so old ids for it become invalid.
    uint8_t generation = used ? (uint8_t)((t->generation + 1) & 0x0F) : 0;
    uint32_t now = self->millis_();

    *t = (Task){0};
    t->fn = fn;
    t->name = name;
    t->periodMs = periodMs;
    t->flags = flags;
    t->generation = generation;
    t->nextRun = now + startDelayMs;
    t->state = startDelayMs > 0 ? TASK_WAITING : TASK_READY;
    self->usedMask_ |= (uint16_t)(1u << i);
    return makeTaskId(i, generation);
  }
  return INVALID_TASK;  // table full
}

TaskId scheduler_addPeriodic(Scheduler* self, const char* name, TaskFn fn, uint32_t periodMs, uint8_t flags,
                              uint32_t startDelayMs) {
  return scheduler_add(self, name, fn, periodMs, (uint8_t)(flags & ~TASK_FLAG_ONESHOT), startDelayMs);
}

TaskId scheduler_addOneShot(Scheduler* self, const char* name, TaskFn fn, uint32_t delayMs, uint8_t flags) {
  return scheduler_add(self, name, fn, 0, (uint8_t)(flags | TASK_FLAG_ONESHOT), delayMs);
}

// ------------------------------------------------------ state transitions

SchedResult scheduler_suspend(Scheduler* self, TaskId id) {
  Task* t = scheduler_lookup(self, id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ESSENTIAL) return SCHED_PROTECTED;
  if (t->state == TASK_SUSPENDED) return SCHED_BAD_STATE;
  t->state = TASK_SUSPENDED;
  return SCHED_OK;
}

SchedResult scheduler_resume(Scheduler* self, TaskId id) {
  Task* t = scheduler_lookup(self, id);
  if (!t) return SCHED_INVALID_ID;
  if (t->state != TASK_SUSPENDED) return SCHED_BAD_STATE;

  uint32_t now = self->millis_();
  if (t->flags & TASK_FLAG_ONESHOT) {
    t->state = TASK_WAITING;  // original deadline; runs at once if already due
  } else if (t->periodMs == 0) {
    t->nextRun = now;
    t->state = TASK_READY;
  } else {
    t->nextRun = now + t->periodMs;
    t->state = TASK_WAITING;
  }
  return SCHED_OK;
}

SchedResult scheduler_terminate(Scheduler* self, TaskId id) {
  Task* t = scheduler_lookup(self, id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ESSENTIAL) return SCHED_PROTECTED;
  t->state = TASK_TERMINATED;
  return SCHED_OK;
}

SchedResult scheduler_delay(Scheduler* self, TaskId id, uint32_t ms) {
  Task* t = scheduler_lookup(self, id);
  if (!t) return SCHED_INVALID_ID;
  if (t->state == TASK_SUSPENDED) return SCHED_BAD_STATE;
  t->nextRun = self->millis_() + ms;
  t->state = TASK_WAITING;
  return SCHED_OK;
}

SchedResult scheduler_setPeriod(Scheduler* self, TaskId id, uint32_t periodMs) {
  Task* t = scheduler_lookup(self, id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ONESHOT) return SCHED_BAD_STATE;
  t->periodMs = periodMs;
  return SCHED_OK;
}

// -------------------------------------------------------------- dispatch

static void scheduler_updateCpuWindow(Scheduler* self, uint32_t now) {
  uint32_t windowMs = timing_elapsed(now, self->windowStartMs_);
  if (windowMs < CPU_WINDOW_MS) return;
  // busy us / window ms == busy / (window * 1000) * 1000  -> permille
  uint32_t permille = self->windowBusyUs_ / windowMs;
  self->cpuPermille_ = (uint16_t)(permille > 1000 ? 1000 : permille);
  self->windowBusyUs_ = 0;
  self->windowStartMs_ = now;
}

static void scheduler_runTask(Scheduler* self, uint8_t index, uint32_t now) {
  Task* t = &self->tasks_[index];
  TaskId id = makeTaskId(index, t->generation);

  // Dispatch latency: how long the task waited after becoming due.
  uint32_t late = timing_reached(now, t->nextRun) ? timing_elapsed(now, t->nextRun) : 0;
  if (late > t->stats.maxLateMs) t->stats.maxLateMs = (uint16_t)(late > 0xFFFF ? 0xFFFF : late);

  t->state = TASK_RUNNING;
  self->current_ = id;
  uint32_t startUs = self->micros_();
  t->fn();
  uint32_t durationUs = timing_elapsed(self->micros_(), startUs);
  self->current_ = INVALID_TASK;

  t->stats.runs++;
  t->stats.lastUs = durationUs;
  t->stats.totalUs += durationUs;
  if (durationUs > t->stats.maxUs) t->stats.maxUs = durationUs;
  self->windowBusyUs_ += durationUs;

  // The task may have suspended, delayed or terminated itself; keep that.
  if (t->state != TASK_RUNNING) return;

  uint32_t after = self->millis_();
  if (t->flags & TASK_FLAG_ONESHOT) {
    t->state = TASK_TERMINATED;
  } else if (t->periodMs == 0) {
    t->nextRun = after;
    t->state = TASK_READY;
  } else {
    t->nextRun = timing_nextDeadline(t->nextRun, t->periodMs, after);
    t->state = TASK_WAITING;
  }
}

bool scheduler_runOnce(Scheduler* self) {
  uint32_t passStartUs = self->micros_();
  uint32_t now = self->millis_();
  scheduler_updateCpuWindow(self, now);

  // Wake every task whose deadline has passed.
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    Task* t = &self->tasks_[i];
    if (t->state == TASK_WAITING && timing_reached(now, t->nextRun)) t->state = TASK_READY;
  }

  // Round robin: scan from the slot after the one that ran last, so every
  // ready task gets a turn before any task runs twice.
  for (uint8_t step = 1; step <= MINIOS_TASK_CAPACITY; step++) {
    uint8_t index = (uint8_t)((self->lastIndex_ + step) % MINIOS_TASK_CAPACITY);
    if (self->tasks_[index].state != TASK_READY) continue;

    self->lastIndex_ = index;
    uint32_t taskUsBefore = self->tasks_[index].stats.totalUs;
    scheduler_runTask(self, index, now);
    uint32_t taskUs = self->tasks_[index].stats.totalUs - taskUsBefore;
    uint32_t passUs = timing_elapsed(self->micros_(), passStartUs);
    self->lastOverheadUs_ = passUs > taskUs ? passUs - taskUs : 0;
    if (self->lastOverheadUs_ > self->maxOverheadUs_) self->maxOverheadUs_ = self->lastOverheadUs_;
    return true;
  }

  self->lastOverheadUs_ = timing_elapsed(self->micros_(), passStartUs);
  if (self->lastOverheadUs_ > self->maxOverheadUs_) self->maxOverheadUs_ = self->lastOverheadUs_;
  return false;
}
