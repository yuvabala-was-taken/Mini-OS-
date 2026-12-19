#include "scheduler.h"

#include "timing.h"

void Scheduler::begin(ClockFn millisFn, ClockFn microsFn) {
  millis_ = millisFn;
  micros_ = microsFn;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    tasks_[i] = Task();
    tasks_[i].state = TASK_TERMINATED;
  }
  usedMask_ = 0;
  lastIndex_ = MINIOS_TASK_CAPACITY - 1;
  current_ = INVALID_TASK;
  windowStartMs_ = millis_();
  windowBusyUs_ = 0;
  cpuPermille_ = 0;
  lastOverheadUs_ = 0;
  maxOverheadUs_ = 0;
}

// ---------------------------------------------------------------- lookup

Task* Scheduler::lookup(TaskId id) {
  return const_cast<Task*>(static_cast<const Scheduler*>(this)->lookup(id));
}

const Task* Scheduler::lookup(TaskId id) const {
  if (id == INVALID_TASK) return nullptr;
  uint8_t index = taskSlotOf(id);
  if (index >= MINIOS_TASK_CAPACITY) return nullptr;
  if (!(usedMask_ & (1u << index))) return nullptr;
  const Task& t = tasks_[index];
  if (makeTaskId(index, t.generation) != id) return nullptr;  // stale id
  if (t.state == TASK_TERMINATED) return nullptr;
  return &t;
}

bool Scheduler::isValid(TaskId id) const {
  return lookup(id) != nullptr;
}

TaskState Scheduler::stateOf(TaskId id) const {
  const Task* t = lookup(id);
  return t ? t->state : TASK_TERMINATED;
}

const Task* Scheduler::slot(uint8_t index) const {
  if (index >= MINIOS_TASK_CAPACITY || !(usedMask_ & (1u << index))) return nullptr;
  return &tasks_[index];
}

TaskId Scheduler::idOfSlot(uint8_t index) const {
  const Task* t = slot(index);
  return t ? makeTaskId(index, t->generation) : INVALID_TASK;
}

uint8_t Scheduler::registeredCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++)
    if (slot(i) && tasks_[i].state != TASK_TERMINATED) n++;
  return n;
}

uint8_t Scheduler::activeCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    if (!slot(i)) continue;
    TaskState s = tasks_[i].state;
    if (s == TASK_READY || s == TASK_RUNNING || s == TASK_WAITING) n++;
  }
  return n;
}

// ---------------------------------------------------------- registration

TaskId Scheduler::add(const char* name, TaskFn fn, uint32_t periodMs, uint8_t flags,
                      uint32_t startDelayMs) {
  if (fn == nullptr) return INVALID_TASK;

  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    Task& t = tasks_[i];
    bool used = usedMask_ & (1u << i);
    if (used && t.state != TASK_TERMINATED) continue;

    // Reusing a slot bumps the generation so old ids for it become invalid.
    uint8_t generation = used ? (uint8_t)((t.generation + 1) & 0x0F) : 0;
    uint32_t now = millis_();

    t = Task();
    t.fn = fn;
    t.name = name;
    t.periodMs = periodMs;
    t.flags = flags;
    t.generation = generation;
    t.nextRun = now + startDelayMs;
    t.state = startDelayMs > 0 ? TASK_WAITING : TASK_READY;
    usedMask_ |= (uint16_t)(1u << i);
    return makeTaskId(i, generation);
  }
  return INVALID_TASK;  // table full
}

TaskId Scheduler::addPeriodic(const char* name, TaskFn fn, uint32_t periodMs, uint8_t flags,
                              uint32_t startDelayMs) {
  return add(name, fn, periodMs, (uint8_t)(flags & ~TASK_FLAG_ONESHOT), startDelayMs);
}

TaskId Scheduler::addOneShot(const char* name, TaskFn fn, uint32_t delayMs, uint8_t flags) {
  return add(name, fn, 0, (uint8_t)(flags | TASK_FLAG_ONESHOT), delayMs);
}

// ------------------------------------------------------ state transitions

SchedResult Scheduler::suspend(TaskId id) {
  Task* t = lookup(id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ESSENTIAL) return SCHED_PROTECTED;
  if (t->state == TASK_SUSPENDED) return SCHED_BAD_STATE;
  t->state = TASK_SUSPENDED;
  return SCHED_OK;
}

SchedResult Scheduler::resume(TaskId id) {
  Task* t = lookup(id);
  if (!t) return SCHED_INVALID_ID;
  if (t->state != TASK_SUSPENDED) return SCHED_BAD_STATE;

  uint32_t now = millis_();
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

SchedResult Scheduler::terminate(TaskId id) {
  Task* t = lookup(id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ESSENTIAL) return SCHED_PROTECTED;
  t->state = TASK_TERMINATED;
  return SCHED_OK;
}

SchedResult Scheduler::delay(TaskId id, uint32_t ms) {
  Task* t = lookup(id);
  if (!t) return SCHED_INVALID_ID;
  if (t->state == TASK_SUSPENDED) return SCHED_BAD_STATE;
  t->nextRun = millis_() + ms;
  t->state = TASK_WAITING;
  return SCHED_OK;
}

SchedResult Scheduler::setPeriod(TaskId id, uint32_t periodMs) {
  Task* t = lookup(id);
  if (!t) return SCHED_INVALID_ID;
  if (t->flags & TASK_FLAG_ONESHOT) return SCHED_BAD_STATE;
  t->periodMs = periodMs;
  return SCHED_OK;
}

// -------------------------------------------------------------- dispatch

void Scheduler::updateCpuWindow(uint32_t now) {
  uint32_t windowMs = timing::elapsed(now, windowStartMs_);
  if (windowMs < CPU_WINDOW_MS) return;
  // busy us / window ms == busy / (window * 1000) * 1000  -> permille
  uint32_t permille = windowBusyUs_ / windowMs;
  cpuPermille_ = (uint16_t)(permille > 1000 ? 1000 : permille);
  windowBusyUs_ = 0;
  windowStartMs_ = now;
}

void Scheduler::runTask(uint8_t index, uint32_t now) {
  Task& t = tasks_[index];
  TaskId id = makeTaskId(index, t.generation);

  // Dispatch latency: how long the task waited after becoming due.
  uint32_t late = timing::reached(now, t.nextRun) ? timing::elapsed(now, t.nextRun) : 0;
  if (late > t.stats.maxLateMs) t.stats.maxLateMs = (uint16_t)(late > 0xFFFF ? 0xFFFF : late);

  t.state = TASK_RUNNING;
  current_ = id;
  uint32_t startUs = micros_();
  t.fn();
  uint32_t durationUs = timing::elapsed(micros_(), startUs);
  current_ = INVALID_TASK;

  t.stats.runs++;
  t.stats.lastUs = durationUs;
  t.stats.totalUs += durationUs;
  if (durationUs > t.stats.maxUs) t.stats.maxUs = durationUs;
  windowBusyUs_ += durationUs;

  // The task may have suspended, delayed or terminated itself; keep that.
  if (t.state != TASK_RUNNING) return;

  uint32_t after = millis_();
  if (t.flags & TASK_FLAG_ONESHOT) {
    t.state = TASK_TERMINATED;
  } else if (t.periodMs == 0) {
    t.nextRun = after;
    t.state = TASK_READY;
  } else {
    t.nextRun = timing::nextDeadline(t.nextRun, t.periodMs, after);
    t.state = TASK_WAITING;
  }
}

bool Scheduler::runOnce() {
  uint32_t passStartUs = micros_();
  uint32_t now = millis_();
  updateCpuWindow(now);

  // Wake every task whose deadline has passed.
  for (uint8_t i = 0; i < MINIOS_TASK_CAPACITY; i++) {
    Task& t = tasks_[i];
    if (t.state == TASK_WAITING && timing::reached(now, t.nextRun)) t.state = TASK_READY;
  }

  // Round robin: scan from the slot after the one that ran last, so every
  // ready task gets a turn before any task runs twice.
  for (uint8_t step = 1; step <= MINIOS_TASK_CAPACITY; step++) {
    uint8_t index = (uint8_t)((lastIndex_ + step) % MINIOS_TASK_CAPACITY);
    if (tasks_[index].state != TASK_READY) continue;

    lastIndex_ = index;
    uint32_t taskUsBefore = tasks_[index].stats.totalUs;
    runTask(index, now);
    uint32_t taskUs = tasks_[index].stats.totalUs - taskUsBefore;
    uint32_t passUs = timing::elapsed(micros_(), passStartUs);
    lastOverheadUs_ = passUs > taskUs ? passUs - taskUs : 0;
    if (lastOverheadUs_ > maxOverheadUs_) maxOverheadUs_ = lastOverheadUs_;
    return true;
  }

  lastOverheadUs_ = timing::elapsed(micros_(), passStartUs);
  if (lastOverheadUs_ > maxOverheadUs_) maxOverheadUs_ = lastOverheadUs_;
  return false;
}
