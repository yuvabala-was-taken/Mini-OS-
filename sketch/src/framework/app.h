// Application framework: the contract between Mini-OS and an application.
//
// An application is a constant table of function pointers (no classes, no
// virtual functions, no heap). On the Uno the table lives in flash, so an
// application costs no SRAM beyond its own state variables.
//
// Lifecycle, as driven by AppManager:
//
//   launch(id) ---> [onExit() of the previous app]
//               --> onInit()        only the first time this app is opened
//               --> onStart()       every time it comes to the foreground
//   while in the foreground:
//               --> onInput(ev)     for every input event
//               --> onUpdate(now)   every updatePeriodMs (0 = never)
//               --> onRender()      whenever a redraw was requested
//   leaving    ---> onExit()
//
// Every callback except onRender may be null.
//
// Application state persists while the app is in the background (the
// original Mini-OS behaviour: the calculator keeps its numbers, the
// stopwatch keeps counting because it is based on millis()). Background apps
// receive no callbacks and cost no CPU time.
//
// onRender() is replayed once per display page (U8g2 page mode, 16 pages for
// 128x128), so it must only draw: no state changes, no input handling.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

typedef uint8_t InputEvent;
enum {
  INPUT_NONE,
  INPUT_LEFT,    // encoder turned one detent counter-clockwise
  INPUT_RIGHT,   // encoder turned one detent clockwise
  INPUT_SELECT,  // short press
  INPUT_BACK,    // long press; handled by the kernel (return to launcher)
};

typedef uint8_t AppFlags;
enum {
  APP_FLAG_NONE = 0,
  APP_FLAG_HIDDEN = 1 << 0,  // not listed in the launcher (the launcher itself)
};

typedef struct {
  const char* name;  // flash string
  void (*onInit)(void);
  void (*onStart)(void);
  void (*onUpdate)(uint32_t nowMs);
  void (*onInput)(InputEvent ev);
  void (*onRender)(void);
  void (*onExit)(void);
  uint16_t updatePeriodMs;
  uint8_t flags;
} AppDescriptor;

// Turns an encoder event into -1 / 0 / +1 for apps that only care about
// direction (most of them).
static inline int8_t inputStep(InputEvent ev) {
  return ev == INPUT_RIGHT ? 1 : (ev == INPUT_LEFT ? -1 : 0);
}
