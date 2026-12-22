# Measurements

Measured values are labelled **measured**. Anything not yet measured on
hardware or in a simulator is labelled **not yet measured**, with
instructions. No numbers here are estimated or invented.

## Uno memory use

Measured with avr-gcc 7.3.0 at -Os and U8g2 2.35.30. Run `avr-size` on
each ELF. Flash includes text and data. Static SRAM includes data and BSS.
The Uno provides 32256 bytes of application flash and 2048 bytes of SRAM.

| Build | Flash (bytes) | Static SRAM (bytes) | Available for stack |
|---|---:|---:|---:|
| Default | 27024 | 848 | 1200 |
| MINIOS_ENABLE_SYSMON=0 | 23926 | 841 | 1207 |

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
