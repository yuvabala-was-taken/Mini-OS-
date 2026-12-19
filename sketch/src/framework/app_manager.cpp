#include "app_manager.h"

#include "../kernel/platform.h"

bool AppManager::begin(const AppDescriptor* const* table, uint8_t count, SwitchHook hook) {
  table_ = nullptr;
  count_ = 0;
  current_ = NO_APP;
  initialized_ = 0;
  renderPending_ = false;
  hook_ = hook;
  if (table == nullptr || count == 0 || count > MAX_APPS) return false;
  table_ = table;
  count_ = count;
  return true;
}

bool AppManager::descriptor(uint8_t id, AppDescriptor& out) const {
  if (!isValid(id)) return false;
  const AppDescriptor* src = (const AppDescriptor*)os_flashReadPtr((const void* const*)&table_[id]);
  os_flashRead(&out, src, sizeof(AppDescriptor));
  return true;
}

const char* AppManager::name(uint8_t id) const {
  AppDescriptor d;
  return descriptor(id, d) ? d.name : nullptr;
}

bool AppManager::isHidden(uint8_t id) const {
  AppDescriptor d;
  return descriptor(id, d) && (d.flags & APP_FLAG_HIDDEN);
}

bool AppManager::launch(uint8_t id) {
  if (!isValid(id)) return false;
  if (id == current_) return true;

  AppDescriptor d;
  if (current_ != NO_APP && descriptor(current_, d) && d.onExit) d.onExit();

  descriptor(id, d);
  current_ = id;
  if (!(initialized_ & (1u << id))) {
    initialized_ |= (uint16_t)(1u << id);
    if (d.onInit) d.onInit();
  }
  if (d.onStart) d.onStart();

  renderPending_ = true;
  if (hook_) hook_(id, d.updatePeriodMs);
  return true;
}

void AppManager::dispatchInput(InputEvent ev) {
  AppDescriptor d;
  if (ev == INPUT_NONE || !descriptor(current_, d)) return;
  if (d.onInput) d.onInput(ev);
  renderPending_ = true;
}

void AppManager::update(uint32_t nowMs) {
  AppDescriptor d;
  if (descriptor(current_, d) && d.onUpdate) d.onUpdate(nowMs);
}

void AppManager::render() {
  AppDescriptor d;
  if (descriptor(current_, d) && d.onRender) d.onRender();
}
