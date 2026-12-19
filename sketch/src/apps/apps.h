// Phase 1 application entry points (one module per app).
#pragma once

enum AppId {
  APP_NONE,
  APP_CALC,
  APP_CLOCK,
  APP_STOPWATCH,
  APP_NOTES,
  APP_GAME
};

extern AppId currentApp;

void exitToMenu();

void runMenu();

void calcEnter();
void runCalculator();

void clockEnter();
void runClock();

void stopwatchEnter();
void runStopwatch();

void notesEnter();
void runNotes();

void gameEnter();
void runFlappyBird();
