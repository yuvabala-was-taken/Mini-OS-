#include "../apps.h"
#include "../../config.h"
#include "../../drivers/display.h"
#include "../../drivers/input.h"

// Non-blocking game loop: the game advances with millis() and can be exited
// with a long press. Short press flaps, or restarts after game over.
static int birdY = 58;
static int birdVelocity = 0;
static int pipeX = 128;
static int gapY = 58;
static int gameScore = 0;
static bool gameOver = false;
static bool gameStarted = false;
static unsigned long lastGameFrame = 0;
static unsigned long lastPipeMove = 0;
static const int PIPE_WIDTH = 14;
static const int PIPE_GAP = 38;
static const int BIRD_X = 24;

void gameEnter() {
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

static void resetGame() {
  gameEnter();
  gameStarted = true;
}

void runFlappyBird() {
  if (selectEvent) {
    selectEvent = false;
    if (gameOver) {
      resetGame();
    } else if (!gameStarted) {
      gameStarted = true;
      birdVelocity = -4;
    } else {
      birdVelocity = -4;
      tone(PIN_BUZZER, 1300, 35);
    }
  }

  if (backEvent) {
    exitToMenu();
    return;
  }

  unsigned long now = millis();
  if (gameStarted && !gameOver && now - lastGameFrame >= 35) {
    lastGameFrame = now;

    birdVelocity += 1;
    if (birdVelocity > 4) birdVelocity = 4;
    birdY += birdVelocity;

    if (now - lastPipeMove >= 35) {
      pipeX -= 2;
      lastPipeMove = now;
    }

    if (pipeX < -PIPE_WIDTH) {
      pipeX = 128;
      gapY = random(34, 88);
      gameScore++;
      tone(PIN_BUZZER, 1900, 25);
    }

    if (birdY < 13 || birdY > 119) gameOver = true;

    if (pipeX < BIRD_X + 7 && pipeX + PIPE_WIDTH > BIRD_X - 5) {
      if (birdY - 4 < gapY - PIPE_GAP / 2 || birdY + 4 > gapY + PIPE_GAP / 2) gameOver = true;
    }
  }

  u8g2.firstPage();
  do {
    display_header(F("FLAPPY BIRD"));
    u8g2.setFont(u8g2_font_6x10_tr);

    char scoreText[16];
    snprintf_P(scoreText, sizeof(scoreText), PSTR("Score: %d"), gameScore);
    u8g2.drawStr(76, 9, scoreText);

    if (gameStarted) {
      u8g2.drawBox(pipeX, 13, PIPE_WIDTH, max(0, gapY - PIPE_GAP / 2 - 13));
      int lowerY = gapY + PIPE_GAP / 2;
      if (lowerY < 126) u8g2.drawBox(pipeX, lowerY, PIPE_WIDTH, 126 - lowerY);
    }

    u8g2.drawDisc(BIRD_X, birdY, 4);
    u8g2.drawPixel(BIRD_X + 2, birdY - 1);

    if (!gameStarted) {
      u8g2.drawFrame(12, 38, 104, 42);
      display_text(22, 51, F("FLAPPY BIRD"));
      display_text(18, 64, F("Click to start/flap"));
      display_text(16, 75, F("Hold to exit"));
    } else if (gameOver) {
      u8g2.drawBox(18, 43, 92, 35);
      u8g2.setDrawColor(0);
      display_text(39, 55, F("GAME OVER"));
      char finalScore[18];
      snprintf_P(finalScore, sizeof(finalScore), PSTR("Score: %d"), gameScore);
      u8g2.drawStr(39, 66, finalScore);
      display_text(24, 75, F("Click: retry"));
      u8g2.setDrawColor(1);
    } else {
      display_text(0, 126, F("Click: flap | Hold: exit"));
    }
  } while (u8g2.nextPage());
}
