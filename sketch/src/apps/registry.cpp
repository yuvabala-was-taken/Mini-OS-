#include "apps.h"

// Index 0 must be the launcher (kernel::LAUNCHER_APP). The order of the
// remaining entries is the order of the launcher menu.
const AppDescriptor* const APP_TABLE[] OS_FLASH = {
    &APP_LAUNCHER,
    &APP_CALCULATOR,
    &APP_CLOCK,
    &APP_STOPWATCH,
    &APP_NOTES,
    &APP_FLAPPY,
#if MINIOS_ENABLE_SYSMON
    &APP_SYSMON,
#endif
};

const uint8_t APP_COUNT = sizeof(APP_TABLE) / sizeof(APP_TABLE[0]);
