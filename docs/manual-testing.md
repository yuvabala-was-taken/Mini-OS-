# Manual regression checklist

Host tests (`make test`) cover the scheduler, timing, kernel, framework
and the arithmetic of the apps. Everything that involves the display, the
encoder, the buzzer or EEPROM must be checked on an Uno or in Wokwi. Tick
every box before merging a change that touches drivers or apps.

Setup: flash the firmware (or start the Wokwi simulation). For the EEPROM
tests on Wokwi, note that the simulated EEPROM is reset when the simulation
restarts.

## Boot and launcher
- [ ] The "MINI OS MAIN MENU" appears with "1. Calculator" highlighted.
- [ ] One encoder detent moves the highlight exactly one row, in both directions.
- [ ] Turning quickly moves several rows (no detents lost, none doubled).
- [ ] The list wraps from the last item to the first and back.
- [ ] The list scrolls (4 rows visible) and shows 6 entries ending in "6. System Monitor".
- [ ] A short click plays the click sound and opens the highlighted app.
- [ ] A long press (≥ 0.5 s) on the launcher does nothing apart from the click sound.
- [ ] The on-board "L" LED blinks every 0.5 s (heartbeat task).

## Calculator
- [ ] Rotating changes A; click → operator; rotate cycles + - * /; click → B.
- [ ] Results: 7+5=12, 7-9=-2, 6*7=42, 9/4=2, 5/0=0.
- [ ] Hold returns to the menu; reopening shows the same numbers and field.

## Clock
- [ ] First open shows 00:00:00 and counts up every second.
- [ ] Click enters SET MODE; rotating adds/removes one minute per detent; click leaves set mode.
- [ ] In set mode, turning back from 00:00 shows 23:59 (fixed: used to show negative fields).
- [ ] Leave for ≥ 30 s via the menu, reopen: time has advanced by the time away.

## Stopwatch
- [ ] Click starts it (RUNNING, hundredths animate); click pauses (PAUSED, time frozen).
- [ ] While paused, one detent resets to 00:00.00; while running, rotating does nothing.
- [ ] Start, go back to the menu, wait ~20 s, reopen: elapsed time includes the time away.

## Notes
- [ ] Rotating changes the framed character through space, A-Z, a-z, 0-9, punctuation.
- [ ] Click moves the frame to the next position; after position 64 it wraps to the first.
- [ ] Hold saves and returns to the menu.
- [ ] Reopen Notes: text unchanged.
- [ ] Reset/power-cycle the board (real hardware), reopen Notes: text persisted.
- [ ] Notes written with the **original** firmware are still shown after upgrading (EEPROM layout unchanged).

## Flappy Bird
- [ ] Start screen shown; click starts the game and flaps.
- [ ] Game speed feels the same as the original firmware (step locked to frames).
- [ ] Each flap and each passed pipe beeps; score increments per pipe.
- [ ] Hitting a pipe or the edge shows GAME OVER with the score; click restarts.
- [ ] Hold exits; reopening resumes the paused game state.

## System Monitor and task manager
- [ ] Page 1/N shows uptime, CPU estimate, task counts, scheduler overhead and the task list
      (input, app, display, heartbeat, memwatch).
- [ ] Uptime increases every refresh (2 per second).
- [ ] Page 2 shows Total 2048 and Static equal to the compiler's "Global variables" figure.
- [ ] "Sampled … ago" stays at 0-1 s.
- [ ] Task pages: input / app / display show "Essential (locked)"; click shows "PROTECTED: essential".
- [ ] heartbeat page: click → "Suspended", state SUSPENDED, the L LED stops blinking.
- [ ] Click again → "Resumed", LED blinks again, run count continues from where it was.
- [ ] Suspend memwatch: "Sampled … ago" on page 2 keeps growing; resume: back to 0-1 s.
- [ ] Leave the monitor with a task suspended, use other apps: everything else works;
      reopen the monitor: the task is still suspended.

## Background timing and switching
- [ ] Start stopwatch, set clock, then cycle through every app twice: no app loses state.
- [ ] Rapid clicking/rotating never freezes the UI.

## Wokwi
- [ ] Web editor: the bundle from `python tools/make_wokwi_bundle.py` builds and runs.
- [ ] VS Code: `wokwi.toml` + `diagram.json` start the simulation from the arduino-cli build.
