// System Monitor / task manager.
//
// Pages (rotate to move between them, hold to go back):
//   1      Overview: uptime, CPU estimate, task counts, task list
//   2      Memory: static / heap / free / stack figures (see sysmem.h)
//   3..    One page per task slot: state and statistics.
//          SELECT suspends or resumes the task, unless it is essential.
//
// The page refreshes twice a second. Everything shown is read live from the
// scheduler; the monitor keeps no copy of the statistics.
#include "../../config.h"

#if MINIOS_ENABLE_SYSMON

#include "board.h"
#include <stdarg.h>

#include "../../drivers/display.h"
#include "../../drivers/sysmem.h"
#include "../../kernel/kernel.h"
#include "../../kernel/timing.h"
#include "../apps.h"

#define PAGE_OVERVIEW (0)
#define PAGE_MEMORY (1)
#define FIRST_TASK_PAGE (2)
#define MESSAGE_MS (1500)

static uint8_t page = PAGE_OVERVIEW;
static const char* message = NULL;  // flash string shown on a task page
static uint32_t messageAt = 0;

// Short and long state names, indexed by TaskState.
static const char STATE_CHARS[] OS_FLASH = "RXWST";
static const char ST_READY[] OS_FLASH = "READY";
static const char ST_RUNNING[] OS_FLASH = "RUNNING";
static const char ST_WAITING[] OS_FLASH = "WAITING";
static const char ST_SUSPENDED[] OS_FLASH = "SUSPENDED";
static const char ST_TERMINATED[] OS_FLASH = "TERMINATED";
static const char* const STATE_NAMES[] OS_FLASH = {ST_READY, ST_RUNNING, ST_WAITING, ST_SUSPENDED,
                                                   ST_TERMINATED};

static const char MSG_SUSPENDED[] OS_FLASH = "Suspended";
static const char MSG_RESUMED[] OS_FLASH = "Resumed";
static const char MSG_PROTECTED[] OS_FLASH = "PROTECTED: essential";
static const char MSG_FAILED[] OS_FLASH = "Not possible";

// Task pages cover every slot that has ever held a task.
static uint8_t usedSlots(void) {
  Scheduler* s = kernel_scheduler();
  uint8_t n = 0;
  for (uint8_t i = 0; i < scheduler_capacity(s); i++)
    if (scheduler_slot(s, i)) n = i + 1;
  return n;
}

static uint8_t pageCount(void) {
  return FIRST_TASK_PAGE + usedSlots();
}

static void onStart(void) {
  message = NULL;
  if (page >= pageCount()) page = PAGE_OVERVIEW;
}

static void onUpdate(uint32_t now) {
  if (message && timing_elapsed(now, messageAt) >= MESSAGE_MS) message = NULL;
  kernel_requestRender();
}

static void toggleTask(uint8_t slotIndex) {
  Scheduler* s = kernel_scheduler();
  TaskId id = scheduler_idOfSlot(s, slotIndex);
  SchedResult r = scheduler_stateOf(s, id) == TASK_SUSPENDED ? scheduler_resume(s, id) : scheduler_suspend(s, id);
  if (r == SCHED_OK) message = scheduler_stateOf(s, id) == TASK_SUSPENDED ? MSG_SUSPENDED : MSG_RESUMED;
  else message = r == SCHED_PROTECTED ? MSG_PROTECTED : MSG_FAILED;
  messageAt = millis();
}

static void onInput(InputEvent ev) {
  int8_t step = inputStep(ev);
  if (step != 0) {
    uint8_t n = pageCount();
    page = (uint8_t)((page + n + step) % n);
    message = NULL;
  } else if (ev == INPUT_SELECT && page >= FIRST_TASK_PAGE) {
    toggleTask(page - FIRST_TASK_PAGE);
  }
}

// ------------------------------------------------------------------ drawing

static void line(uint8_t row, const char* fmt, ...) {
  char buf[22];  // 21 characters fit across 128 px in the 6x10 font
  va_list args;
  va_start(args, fmt);
  vsnprintf_P(buf, sizeof(buf), fmt, args);
  va_end(args);
  u8g2_DrawStr(&u8g2, 0, 23 + row * 11, buf);
}

static void drawHeader(const char* title) {
  display_header(title);
  char buf[8];
  snprintf_P(buf, sizeof(buf), PSTR("%u/%u"), page + 1, pageCount());
  u8g2_DrawStr(&u8g2, 128 - 6 * strlen(buf), 9, buf);
}

static void drawOverview(void) {
  Scheduler* s = kernel_scheduler();
  drawHeader(PSTR("SYSTEM MONITOR"));

  uint32_t up = kernel_uptimeMs() / 1000UL;
  line(0, PSTR("Up %lud %02lu:%02lu:%02lu"), up / 86400UL, up / 3600UL % 24UL, up / 60UL % 60UL,
       up % 60UL);
  uint16_t cpu = scheduler_cpuPermille(s);
  line(1, PSTR("CPU est %u.%u%%"), cpu / 10, cpu % 10);
  line(2, PSTR("Tasks %u reg %u act"), scheduler_registeredCount(s), scheduler_activeCount(s));
  line(3, PSTR("Sched ovh %luus max"), (unsigned long)scheduler_maxOverheadUs(s));

  u8g2_DrawHLine(&u8g2, 0, 59, 128);
  // Compact task list: name, state letter, run count.
  uint8_t row = 4;
  for (uint8_t i = 0; i < scheduler_capacity(s) && row < 10; i++) {
    const Task* t = scheduler_slot(s, i);
    if (!t) continue;
    line(row++, PSTR("%-9S%c %9lu"), t->name, pgm_read_byte(&STATE_CHARS[t->state]),
         (unsigned long)t->stats.runs);
  }
}

static void drawMemory(void) {
  drawHeader(PSTR("MEMORY (bytes)"));
  line(0, PSTR("Total SRAM   %5u"), sysmem_totalBytes());
  line(1, PSTR("Static       %5u"), sysmem_staticBytes());
  line(2, PSTR("Heap         %5u"), sysmem_heapBytes());
  line(3, PSTR("Free now   ~ %5u"), sysmem_freeNow());
  line(4, PSTR("Stack peak ~ %5u"), sysmem_stackPeak());
  line(5, PSTR("Never used ~ %5u"), sysmem_neverUsed());
  uint32_t age = timing_elapsed(millis(), sysmem_sampledAtMs()) / 1000UL;
  line(6, PSTR("Sampled %lus ago"), age);
  line(8, PSTR("~ = runtime estimate"));
}

static void drawTask(uint8_t slotIndex) {
  Scheduler* s = kernel_scheduler();
  const Task* t = scheduler_slot(s, slotIndex);
  drawHeader(PSTR("TASK"));
  if (!t) return;

  line(0, PSTR("%S"), t->name);
  line(1, PSTR("ID 0x%02X slot %u"), scheduler_idOfSlot(s, slotIndex), slotIndex);
  line(2, PSTR("%S"), (const char*)pgm_read_ptr(&STATE_NAMES[t->state]));
  if (t->flags & TASK_FLAG_ONESHOT) line(3, PSTR("One-shot"));
  else line(3, PSTR("Period %lu ms"), (unsigned long)t->periodMs);
  line(4, PSTR("Runs %lu"), (unsigned long)t->stats.runs);
  line(5, PSTR("Last %lu us"), (unsigned long)t->stats.lastUs);
  line(6, PSTR("Max  %lu us"), (unsigned long)t->stats.maxUs);
  line(7, PSTR("Late max %u ms"), t->stats.maxLateMs);

  if (message) line(9, PSTR("%S"), message);
  else if (t->flags & TASK_FLAG_ESSENTIAL) line(9, PSTR("Essential (locked)"));
  else if (t->state == TASK_SUSPENDED) line(9, PSTR("SELECT: resume"));
  else if (t->state != TASK_TERMINATED) line(9, PSTR("SELECT: suspend"));
}

static void onRender(void) {
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
  if (page == PAGE_OVERVIEW) drawOverview();
  else if (page == PAGE_MEMORY) drawMemory();
  else drawTask(page - FIRST_TASK_PAGE);
}

static const char NAME[] OS_FLASH = "System Monitor";

const AppDescriptor APP_SYSMON OS_FLASH = {
    NAME, NULL, onStart, onUpdate, onInput, onRender, NULL, 500, APP_FLAG_NONE,
};

#endif  // MINIOS_ENABLE_SYSMON
