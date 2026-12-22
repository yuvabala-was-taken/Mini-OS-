// Flappy Bird: SELECT starts / flaps, or restarts after game over.
//
// Pacing: in the original sketch one physics step ran per main-loop pass
// (at most one per 35 ms), and every pass also redrew the whole screen. A
// frame of this 128x128 I2C display takes longer than 35 ms, so the game
// effectively advanced one step per drawn frame. The kernel decouples
// updates from drawing, which would make the game run faster than before.
// To keep the original game speed, a new step is taken only after the
// previous one has been drawn (kernel_frameCount() moved on) AND at least
// 35 ms have passed: the same "step, then draw" rhythm as the original.
#include "board.h"

#include "../../config.h"
#include "../../drivers/display.h"
#include "../../kernel/kernel.h"
#include "../../kernel/timing.h"
#include "../apps.h"

#define FRAME_MS (35)
#define PIPE_WIDTH (14)
#define PIPE_GAP (38)
#define BIRD_X (24)

static int birdY = 58;
static int birdVelocity = 0;
static int pipeX = 128;
static int gapY = 58;
static int gameScore = 0;
static bool gameOver = false;
static bool gameStarted = false;
static uint32_t lastGameFrame = 0;
static uint32_t lastPipeMove = 0;
static uint32_t stepFrame = 0;  // kernel frame count when the last step ran

static void resetState(void) {
  birdY = 58;
  birdVelocity = 0;
  pipeX = 128;
  gapY = 58;
  gameScore = 0;
  gameOver = false;
  gameStarted = false;
  lastGameFrame = millis();
  lastPipeMove = millis();
}

static void onInit(void) {
  resetState();
}

static void onInput(InputEvent ev) {
  if (ev != INPUT_SELECT) return;
  if (gameOver) {
    resetState();
    gameStarted = true;
  } else if (!gameStarted) {
    gameStarted = true;
    birdVelocity = -4;
  } else {
    birdVelocity = -4;
    beep(1300, 35);
  }
}

static void physicsStep(uint32_t now) {
  birdVelocity += 1;
  if (birdVelocity > 4) birdVelocity = 4;
  birdY += birdVelocity;

  if (timing_elapsed(now, lastPipeMove) >= FRAME_MS) {
    pipeX -= 2;
    lastPipeMove = now;
  }

  if (pipeX < -PIPE_WIDTH) {
    pipeX = 128;
    gapY = 34 + random() % 54;
    gameScore++;
    beep(1900, 25);
  }

  // Collision with the screen edges or a pipe.
  if (birdY < 13 || birdY > 119) gameOver = true;
  if (pipeX < BIRD_X + 7 && pipeX + PIPE_WIDTH > BIRD_X - 5) {
    if (birdY - 4 < gapY - PIPE_GAP / 2 || birdY + 4 > gapY + PIPE_GAP / 2) gameOver = true;
  }
}

static void onUpdate(uint32_t now) {
  if (!gameStarted || gameOver) return;
  if (kernel_frameCount() == stepFrame) return;  // last step not drawn yet
  if (timing_elapsed(now, lastGameFrame) < FRAME_MS) return;

  lastGameFrame = now;
  physicsStep(now);
  stepFrame = kernel_frameCount();
  kernel_requestRender();
}

static void onRender(void) {
  display_header(PSTR("FLAPPY BIRD"));
  u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);

  char text[16];
  snprintf_P(text, sizeof(text), PSTR("Score: %d"), gameScore);
  u8g2_DrawStr(&u8g2, 76, 9, text);

  if (gameStarted) {
    u8g2_DrawBox(&u8g2, pipeX, 13, PIPE_WIDTH, gapY > PIPE_GAP / 2 + 13 ? gapY - PIPE_GAP / 2 - 13 : 0);
    int lowerY = gapY + PIPE_GAP / 2;
    if (lowerY < 126) u8g2_DrawBox(&u8g2, pipeX, lowerY, PIPE_WIDTH, 126 - lowerY);
  }

  u8g2_DrawDisc(&u8g2, BIRD_X, birdY, 4, U8G2_DRAW_ALL);
  u8g2_DrawPixel(&u8g2, BIRD_X + 2, birdY - 1);

  if (!gameStarted) {
    u8g2_DrawFrame(&u8g2, 12, 38, 104, 42);
    display_text(22, 51, PSTR("FLAPPY BIRD"));
    display_text(18, 64, PSTR("Click to start/flap"));
    display_text(16, 75, PSTR("Hold to exit"));
  } else if (gameOver) {
    u8g2_DrawBox(&u8g2, 18, 43, 92, 35);
    u8g2_SetDrawColor(&u8g2, 0);
    display_text(39, 55, PSTR("GAME OVER"));
    u8g2_DrawStr(&u8g2, 39, 66, text);  // same "Score: N" text
    display_text(24, 75, PSTR("Click: retry"));
    u8g2_SetDrawColor(&u8g2, 1);
  } else {
    display_text(0, 126, PSTR("Click: flap | Hold: exit"));
  }
}

static const char NAME[] OS_FLASH = "Flappy Bird";

const AppDescriptor APP_FLAPPY OS_FLASH = {
    NAME, onInit, NULL, onUpdate, onInput, onRender, NULL, 5, APP_FLAG_NONE,
};
