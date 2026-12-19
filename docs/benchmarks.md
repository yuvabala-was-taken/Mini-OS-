# Measurements

Measured values are labelled **measured**. Anything not yet measured on
hardware or in a simulator is labelled **not yet measured**, with
instructions. No numbers here are estimated or invented.

## Toolchain used for the measurements

* arduino-cli 1.5.1 (bundled with Arduino IDE 2); CI pins 1.1.1. The
  arduino-cli version does not affect the compiler output, which comes
  from the core.
* Core `arduino:avr` 1.8.6 → avr-gcc 7.3.0-atmel3.6.1-arduino7
* Library U8g2 2.35.30
* Board `arduino:avr:uno` (ATmega328P): 32256 bytes of flash usable
  (32 KB minus the 512-byte bootloader), 2048 bytes of SRAM, 1024 bytes of
  EEPROM.

## Flash and static SRAM (measured)

"Static SRAM" is `.data + .bss`, the compiler's "Global variables use …"
figure. The remainder is shared by the stack (and the heap, which Mini-OS
never uses).

| Build                                         | Flash (bytes)  | Static SRAM (bytes) | Left for stack |
|-----------------------------------------------|---------------:|--------------------:|---------------:|
| Original `sketch.ino` (baseline, commit f2c9974) | 22096 (68%) | 1383 (67%)          | 665            |
| Phase 1: modules, strings moved to flash      | 22350 (69%)    | 818 (39%)           | 1230           |
| Final, default (`SYSMON=1`, `HEARTBEAT=1`)    | **29428 (91%)**| **1167 (56%)**      | **881**        |
| Final, `MINIOS_ENABLE_SYSMON=0`               | 26466 (82%)    | 1144 (55%)          | 904            |
| Final, `SYSMON=0`, `HEARTBEAT=0`              | 26376 (81%)    | 1144 (55%)          | 904            |
| Flat Wokwi bundle (`tools/make_wokwi_bundle.py`) | 29428       | 1167                | 881            |

Observations:

* Moving the menu, help and label strings from SRAM to flash (`F()`,
  `PSTR`, `PROGMEM`) freed **565 bytes** of SRAM. That saving pays for the
  kernel: the final firmware has *more* free SRAM than the original
  (881 vs 665 bytes) despite adding the scheduler and its statistics.
* Kernel + scheduler + statistics cost 290 bytes of static SRAM (the
  `Scheduler` object: 8 task slots × 33 bytes plus bookkeeping).
* The System Monitor costs 2962 bytes of flash, mostly formatted 32-bit
  number printing, and 23 bytes of SRAM.
* Flash is at 91%. About 2.8 KB remain for new apps; disabling the
  monitor frees another 3 KB.

### Largest static SRAM users in the final build (measured, `avr-nm`)

| Symbol                         | Bytes | Owner                              |
|--------------------------------|------:|------------------------------------|
| `kernel::scheduler_`           | 290   | task table + scheduler state       |
| `u8g2`                         | 150   | U8g2 display object                |
| `buf` (U8g2 page buffer)       | 128   | one 128×8-pixel page               |
| `noteText`                     | 65    | Notes app                          |
| TWI/Wire buffers (5 × 32)      | 160   | Arduino Wire library               |
| `u8x8_d_sh1107_128x128_init_seq` | 45  | U8g2 display init sequence         |

## Runtime figures (not yet measured)

These need the firmware running on an Uno or in Wokwi. No simulator or
board was available when this work was done, so **none of the following
has been measured yet**. The firmware measures all of them itself; read
them from the System Monitor:

| Quantity                          | Where to read it                                    |
|-----------------------------------|-----------------------------------------------------|
| Scheduler overhead per pass       | Monitor page 1, "Sched ovh … max"                    |
| Display frame time                | Task page `display`: "Last" / "Max" (µs)            |
| Input task execution time         | Task page `input`: "Last" / "Max"                   |
| Scheduling latency (worst case)   | Each task page: "Late max … ms"                     |
| CPU utilisation estimate          | Monitor page 1, "CPU est"                           |
| Peak stack use / headroom         | Monitor page 2, "Stack peak" / "Never used"         |

Suggested procedure, so results are comparable:

1. Power on, open each app once and use it for ~30 s (Flappy Bird: play a
   round), then open System Monitor.
2. Record the figures above for each task.
3. Record the board/simulator (real Uno or Wokwi) next to each number.
   Wokwi simulates the AVR cycle-accurately, but its I2C display timing may
   differ from a real SH1107, so frame times in particular can differ.

What to expect, from the design rather than measurement: the display task
dominates both CPU time and `Late max`, because a whole frame is sent over
I2C while the scheduler waits. The other tasks should run in the tens of
microseconds.
