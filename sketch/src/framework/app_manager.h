// AppManager: owns the application registry and the foreground application.
//
// It knows nothing about hardware or the scheduler; the kernel connects it to
// both. That keeps it testable on a desktop.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "app.h"

#define MAX_APPS (16)
#define NO_APP (0xFF)
typedef void (*SwitchHook)(uint8_t appId, uint16_t updatePeriodMs);

typedef struct {
  const AppDescriptor* const* table_;
  uint8_t count_;
  uint8_t current_;
  uint16_t initialized_;  // bit per app: onInit() has run
  bool renderPending_;
  SwitchHook hook_;
} AppManager;

// Called after every switch, with the new app's update period, so the
// kernel can retime the task that drives onUpdate().

// table: array of pointers to descriptors. On the AVR both the array and
// the descriptors must be in flash (OS_FLASH).
// Returns false if count is 0 or larger than MAX_APPS.
bool manager_begin(AppManager* self, const AppDescriptor* const* table, uint8_t count, SwitchHook hook);

static inline uint8_t manager_count(AppManager* self) { return self->count_; }
static inline uint8_t manager_current(AppManager* self) { return self->current_; }
static inline bool manager_isValid(AppManager* self, uint8_t id) { return id < self->count_; }

// Copies the descriptor out of flash. Returns false for an invalid id.
bool manager_descriptor(AppManager* self, uint8_t id, AppDescriptor* out);
const char* manager_name(AppManager* self, uint8_t id);  // flash string, or null
bool manager_isHidden(AppManager* self, uint8_t id);

// Switches the foreground app. Launching the current app again is a no-op
// that returns true. Returns false (and changes nothing) for invalid ids.
bool manager_launch(AppManager* self, uint8_t id);

void manager_dispatchInput(AppManager* self, InputEvent ev);  // to the foreground app
void manager_update(AppManager* self, uint32_t nowMs);        // foreground onUpdate
void manager_render(AppManager* self);                      // foreground onRender (one page)

// Redraw bookkeeping: launch() and dispatchInput() request a redraw
// automatically; apps request one after changing what is on screen.
static inline void manager_requestRender(AppManager* self) { self->renderPending_ = true; }
static inline bool manager_renderPending(AppManager* self) { return self->renderPending_; }
static inline void manager_clearRenderRequest(AppManager* self) { self->renderPending_ = false; }
