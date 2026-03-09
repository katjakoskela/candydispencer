#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <ESP32Servo.h>
#include <Preferences.h>

// ================= TFT =================
#define TFT_CS   5
#define TFT_DC   16
#define TFT_RST  4

// ================= ENCODERS =================
#define ENC_UD_CLK 32
#define ENC_UD_DT  33
#define ENC_UD_SW  25
#define ENC_LR_CLK 26
#define ENC_LR_DT  27
#define ENC_LR_SW  14

// ================= SERVO =================
#define SERVO_PIN 13
Servo candyServo;
int servoPosition = 0;
const int STEP_ANGLE = 45;

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// ================= HIGHSCORES =================
Preferences preferences;

int high1 = 0;
int high2 = 0;
int high3 = 0;

// ================= GAME =================
enum GameState { MENU, PLAYING, GAME_OVER };
enum Direction { UP, DOWN, LEFT, RIGHT };
enum ConfirmState { NONE, CONFIRM_RESTART };

GameState gameState = MENU;
ConfirmState confirmState = NONE;
Direction direction = RIGHT;

#define GRID_SIZE 6
#define MAX_SNAKE 100

int snakeX[MAX_SNAKE];
int snakeY[MAX_SNAKE];
int snakeLength = 1;

int appleX, appleY;
int applesEaten = 0;

unsigned long lastMove = 0;
unsigned long gameOverTime = 0;

int lastCLK_UD;
int lastCLK_LR;

bool pressedUD = false;
unsigned long pressUD = 0;
#define LONG_PRESS 800;

// ================= SERVO FUNCTION =================
void dispenseCandy() {
  int target = servoPosition + STEP_ANGLE;
  if (target > 180) target = 0;

  if (target > servoPosition) {
    for (int pos = servoPosition; pos <= target; pos++) {
      candyServo.write(pos);
      delay(8);
    }
  } else {
    for (int pos = servoPosition; pos >= target; pos--) {
      candyServo.write(pos);
      delay(8);
    }
  }

  servoPosition = target;
}

// ================= UPDATE HIGHSCORES =================
void updateHighScores(int score) {

  if (score > high1) {
    high3 = high2;
    high2 = high1;
    high1 = score;
  }
  else if (score > high2) {
    high3 = high2;
    high2 = score;
  }
  else if (score > high3) {
    high3 = score;
  }

  preferences.putInt("h1", high1);
  preferences.putInt("h2", high2);
  preferences.putInt("h3", high3);
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(ENC_UD_CLK, INPUT_PULLUP);
  pinMode(ENC_UD_DT, INPUT_PULLUP);
  pinMode(ENC_UD_SW, INPUT_PULLUP);
  pinMode(ENC_LR_CLK, INPUT_PULLUP);
  pinMode(ENC_LR_DT, INPUT_PULLUP);
  pinMode(ENC_LR_SW, INPUT_PULLUP);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);

  candyServo.attach(SERVO_PIN);
  candyServo.write(0);

  // LADATAAN HIGHSCORES
  preferences.begin("snake", false);
  high1 = preferences.getInt("h1", 0);
  high2 = preferences.getInt("h2", 0);
  high3 = preferences.getInt("h3", 0);

  lastCLK_UD = digitalRead(ENC_UD_CLK);
  lastCLK_LR = digitalRead(ENC_LR_CLK);

  drawMenu();
}

// ================= LOOP =================
void loop() {
  handleButton();
  handleEncoders();

  if (gameState == PLAYING) updateGame();

  if (gameState == GAME_OVER && millis() - gameOverTime > 4000) {
    gameState = MENU;
    drawMenu();
  }
}

// ================= MENU =================
void drawMenu() {
  tft.fillScreen(ST77XX_BLACK);

  tft.setCursor(20, 40);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("CandySnake");

  tft.setCursor(30, 65);
  tft.setTextColor(ST77XX_YELLOW);
  tft.println("Press to Start");

  // TOP SCORES
  tft.setCursor(20, 95);
  tft.setTextColor(ST77XX_GREEN);
  tft.println("TOP:");

  tft.setCursor(20, 110);
  tft.print(high1);

  tft.setCursor(60, 110);
  tft.print(high2);

  tft.setCursor(100, 110);
  tft.print(high3);
}

// ================= START GAME =================
void startGame() {
  applesEaten = 0;
  snakeLength = 1;
  direction = RIGHT;
  gameState = PLAYING;

  snakeX[0] = 78;
  snakeY[0] = 60;

  spawnApple();
  tft.fillScreen(ST77XX_BLACK);
}

// ================= SPAWN APPLE =================
void spawnApple() {
  appleX = random(0, 160 / GRID_SIZE) * GRID_SIZE;
  appleY = random(0, 128 / GRID_SIZE) * GRID_SIZE;
}

// ================= UPDATE GAME =================
void updateGame() {
  if (millis() - lastMove > 250) {
    lastMove = millis();

    for (int i = snakeLength - 1; i > 0; i--) {
      snakeX[i] = snakeX[i - 1];
      snakeY[i] = snakeY[i - 1];
    }

    switch (direction) {
      case UP:    snakeY[0] -= GRID_SIZE; break;
      case DOWN:  snakeY[0] += GRID_SIZE; break;
      case LEFT:  snakeX[0] -= GRID_SIZE; break;
      case RIGHT: snakeX[0] += GRID_SIZE; break;
    }

    if (checkCollision()) {
      gameState = GAME_OVER;
      gameOverTime = millis();

      drawGameOver();
      updateHighScores(applesEaten);

      int portions = applesEaten / 2;

     if (portions > 0) {
  for (int i = 0; i < portions; i++) {
    dispenseCandy();
    delay(300);
  }
}

      return;
    }

    if (snakeX[0] == appleX && snakeY[0] == appleY) {
      if (snakeLength < MAX_SNAKE) snakeLength++;
      applesEaten++;
      spawnApple();
    }

    drawGame();
  }
}

// ================= DRAW GAME =================
void drawGame() {
  tft.fillScreen(ST77XX_BLACK);

  tft.fillRect(appleX, appleY, GRID_SIZE, GRID_SIZE, ST77XX_RED);

  for (int i = 0; i < snakeLength; i++) {
    tft.fillRect(snakeX[i], snakeY[i], GRID_SIZE, GRID_SIZE, ST77XX_GREEN);
  }

  tft.setCursor(2, 2);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print("Apples: ");
  tft.print(applesEaten);
}

// ================= COLLISION =================
bool checkCollision() {
  if (snakeX[0] < 0 || snakeX[0] >= 160 ||
      snakeY[0] < 0 || snakeY[0] >= 128) {
    return true;
  }

  for (int i = 1; i < snakeLength; i++) {
    if (snakeX[0] == snakeX[i] &&
        snakeY[0] == snakeY[i]) {
      return true;
    }
  }

  return false;
}

// ================= GAME OVER =================
void drawGameOver() {
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_RED);
  tft.setCursor(20, 30);
  tft.println("GAME OVER");

  tft.setTextSize(1);
  tft.setCursor(40, 70);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print("Apples: ");
  tft.print(applesEaten);

  // TOP SCORES
  tft.setCursor(20, 100);
  tft.setTextColor(ST77XX_CYAN);
  tft.print("TOP:");

  tft.setCursor(20, 110);
  tft.print(high1);

  tft.setCursor(60, 110);
  tft.print(high2);

  tft.setCursor(100, 110);
  tft.print(high3);
}

// ================= ENCODERS =================
void handleEncoders() {
  int currentCLK_UD = digitalRead(ENC_UD_CLK);
  if (currentCLK_UD != lastCLK_UD && currentCLK_UD == LOW) {
    int dtValue = digitalRead(ENC_UD_DT);
    direction = (dtValue == LOW) ? DOWN : UP;
  }
  lastCLK_UD = currentCLK_UD;

  int currentCLK_LR = digitalRead(ENC_LR_CLK);
  if (currentCLK_LR != lastCLK_LR && currentCLK_LR == LOW) {
    int dtValue = digitalRead(ENC_LR_DT);
    direction = (dtValue == LOW) ? LEFT : RIGHT;
  }
  lastCLK_LR = currentCLK_LR;
}

// ================= BUTTON =================
void handleButton() {
  if (digitalRead(ENC_UD_SW) == LOW && !pressedUD) {
    pressedUD = true;
    pressUD = millis();
  }

  if (digitalRead(ENC_UD_SW) == HIGH && pressedUD) {
    pressedUD = false;

    if (gameState == MENU) {
      startGame();
    }
  }
}
