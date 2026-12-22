// Application registry.
//
// To add an application:
//   1. create src/apps/<name>/<name>.c defining
//        const AppDescriptor APP_<NAME> OS_FLASH = { ... };
//   2. declare it below
//   3. add it to APP_TABLE in registry.c
// The kernel and the launcher need no changes: the launcher lists every
// non-hidden entry of the table.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "../config.h"
#include "../framework/app.h"
#include "../kernel/platform.h"

extern const AppDescriptor APP_LAUNCHER;
extern const AppDescriptor APP_CALCULATOR;
extern const AppDescriptor APP_CLOCK;
extern const AppDescriptor APP_STOPWATCH;
extern const AppDescriptor APP_NOTES;
extern const AppDescriptor APP_FLAPPY;
#if MINIOS_ENABLE_SYSMON
extern const AppDescriptor APP_SYSMON;
#endif

extern const AppDescriptor* const APP_TABLE[];
extern const uint8_t APP_COUNT;
