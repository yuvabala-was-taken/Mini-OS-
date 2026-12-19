// AppManager: owns the application registry and the foreground application.
//
// It knows nothing about hardware or the scheduler; the kernel connects it to
// both. That keeps it testable on a desktop.
#pragma once

#include <stdint.h>

#include "app.h"

class AppManager {
 public:
  static const uint8_t MAX_APPS = 16;
  static const uint8_t NO_APP = 0xFF;

  // Called after every switch, with the new app's update period, so the
  // kernel can retime the task that drives onUpdate().
  typedef void (*SwitchHook)(uint8_t appId, uint16_t updatePeriodMs);

  // table: array of pointers to descriptors. On the AVR both the array and
  // the descriptors must be in flash (OS_FLASH).
  // Returns false if count is 0 or larger than MAX_APPS.
  bool begin(const AppDescriptor* const* table, uint8_t count, SwitchHook hook = nullptr);

  uint8_t count() const { return count_; }
  uint8_t current() const { return current_; }
  bool isValid(uint8_t id) const { return id < count_; }

  // Copies the descriptor out of flash. Returns false for an invalid id.
  bool descriptor(uint8_t id, AppDescriptor& out) const;
  const char* name(uint8_t id) const;  // flash string, or null
  bool isHidden(uint8_t id) const;

  // Switches the foreground app. Launching the current app again is a no-op
  // that returns true. Returns false (and changes nothing) for invalid ids.
  bool launch(uint8_t id);

  void dispatchInput(InputEvent ev);  // to the foreground app
  void update(uint32_t nowMs);        // foreground onUpdate
  void render();                      // foreground onRender (one page)

  // Redraw bookkeeping: launch() and dispatchInput() request a redraw
  // automatically; apps request one after changing what is on screen.
  void requestRender() { renderPending_ = true; }
  bool renderPending() const { return renderPending_; }
  void clearRenderRequest() { renderPending_ = false; }

 private:
  const AppDescriptor* const* table_ = nullptr;
  uint8_t count_ = 0;
  uint8_t current_ = NO_APP;
  uint16_t initialized_ = 0;  // bit per app: onInit() has run
  bool renderPending_ = false;
  SwitchHook hook_ = nullptr;
};
