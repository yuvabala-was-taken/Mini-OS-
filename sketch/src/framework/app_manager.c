#include "app_manager.h"

#include "../kernel/platform.h"

bool manager_begin(AppManager* self, const AppDescriptor* const* table, uint8_t count, SwitchHook hook) {
  self->table_ = NULL;
  self->count_ = 0;
  self->current_ = NO_APP;
  self->initialized_ = 0;
  self->renderPending_ = false;
  self->hook_ = hook;
  if (table == NULL || count == 0 || count > MAX_APPS) return false;
  self->table_ = table;
  self->count_ = count;
  return true;
}

bool manager_descriptor(AppManager* self, uint8_t id, AppDescriptor* out) {
  if (!manager_isValid(self, id)) return false;
  const AppDescriptor* src = (const AppDescriptor*)os_flashReadPtr((const void* const*)&self->table_[id]);
  os_flashRead(out, src, sizeof(AppDescriptor));
  return true;
}

const char* manager_name(AppManager* self, uint8_t id) {
  AppDescriptor d;
  return manager_descriptor(self, id, &d) ? d.name : NULL;
}

bool manager_isHidden(AppManager* self, uint8_t id) {
  AppDescriptor d;
  return manager_descriptor(self, id, &d) && (d.flags & APP_FLAG_HIDDEN);
}

bool manager_launch(AppManager* self, uint8_t id) {
  if (!manager_isValid(self, id)) return false;
  if (id == self->current_) return true;

  AppDescriptor d;
  if (self->current_ != NO_APP && manager_descriptor(self, self->current_, &d) && d.onExit) d.onExit();

  manager_descriptor(self, id, &d);
  self->current_ = id;
  if (!(self->initialized_ & (1u << id))) {
    self->initialized_ |= (uint16_t)(1u << id);
    if (d.onInit) d.onInit();
  }
  if (d.onStart) d.onStart();

  self->renderPending_ = true;
  if (self->hook_) self->hook_(id, d.updatePeriodMs);
  return true;
}

void manager_dispatchInput(AppManager* self, InputEvent ev) {
  AppDescriptor d;
  if (ev == INPUT_NONE || !manager_descriptor(self, self->current_, &d)) return;
  if (d.onInput) d.onInput(ev);
  self->renderPending_ = true;
}

void manager_update(AppManager* self, uint32_t nowMs) {
  AppDescriptor d;
  if (manager_descriptor(self, self->current_, &d) && d.onUpdate) d.onUpdate(nowMs);
}

void manager_render(AppManager* self) {
  AppDescriptor d;
  if (manager_descriptor(self, self->current_, &d) && d.onRender) d.onRender();
}
