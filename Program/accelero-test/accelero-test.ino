#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "LIS3DHTR.h"

// --- PINEK ÉS HARDVER BEÁLLÍTÁSOK ---
#define TFT_CS   10
#define TFT_DC    9
#define BUTTON_PIN 2
#define BUZZER_PIN 5

// ILI9341 TFT Kijelző (240x320)
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC);

// LIS3DHTR Gyorsulásmérő (I2C)
LIS3DHTR<TwoWire> lis;

// --- TETRIS MÉRETEK ÉS KONSTANSOK ---
#define GRID_W 10
#define GRID_H 20
#define BLOCK_SIZE 12 // 10x12 = 120px széles játéktér (félig tölti ki a 240px képernyőt)
#define OFFSET_X 10
#define OFFSET_Y 10

// Színek (RGB565)
#define COLOR_BG        ILI9341_BLACK
#define COLOR_GRID      0x2104 // Sötétszürke keret
#define COLOR_TEXT      ILI9341_WHITE

const uint16_t SHAPE_COLORS[8] = {
  ILI9341_BLACK,   // 0: Üres
  ILI9341_CYAN,    // 1: I
  ILI9341_BLUE,    // 2: J
  ILI9341_ORANGE,  // 3: L
  ILI9341_YELLOW,  // 4: O
  ILI9341_GREEN,   // 5: S
  ILI9341_MAGENTA, // 6: T
  ILI9341_RED      // 7: Z
};

// 4x4-es Tetromino formák
const byte SHAPES[7][4][4] = {
  // I
  {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},
  // J
  {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
  // L
  {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
  // O
  {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
  // S
  {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
  // T
  {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
  // Z
  {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}
};

// Játéktér mátrix
byte grid[GRID_H][GRID_W] = {0};

// Aktuális elem állapota
int currentShape = 0;
byte currentPiece[4][4];
int pieceX = 3;
int pieceY = 0;

// Játékállapot
unsigned long lastDropTime = 0;
int dropInterval = 500; // Esési sebesség (ms)
long score = 0;
bool gameOver = false;

// --- DŐLÉS ÉS GOMB KEZELÉS ---
unsigned long lastMoveTime = 0;
const int moveInterval = 150; // Mozgási érzékenység (ms)

// ==========================================
// 1. SOUND MODULE (Hangok)
// ==========================================
void playSound(int type) {
  switch (type) {
    case 1: tone(BUZZER_PIN, 440, 50); break;  // Mozgás / Dőlés
    case 2: tone(BUZZER_PIN, 880, 80); break;  // Leérkezés / Gomb
    case 3:                                    // Sor eltűnés
      tone(BUZZER_PIN, 523, 100); delay(100);
      tone(BUZZER_PIN, 659, 150);
      break;
    case 4: tone(BUZZER_PIN, 150, 400); break; // Game Over
  }
}

// ==========================================
// 2. DISPLAY MODULE (Kijelzés & UI)
// ==========================================
void drawBlock(int x, int y, uint16_t color) {
  int screenX = OFFSET_X + (x * BLOCK_SIZE);
  int screenY = OFFSET_Y + (y * BLOCK_SIZE);
  tft.fillRect(screenX, screenY, BLOCK_SIZE - 1, BLOCK_SIZE - 1, color);
}

void drawUI() {
  // Keret megrajzolása
  tft.drawRect(OFFSET_X - 2, OFFSET_Y - 2, (GRID_W * BLOCK_SIZE) + 4, (GRID_H * BLOCK_SIZE) + 4, COLOR_GRID);

  // Infó panel jobb oldalon (2.8"-es kijelző jobb fele)
  tft.setCursor(140, 20);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.print("TETRIS");

  tft.setCursor(140, 70);
  tft.setTextSize(1);
  tft.print("PONTSZAM:");
  
  tft.setCursor(140, 85);
  tft.setTextSize(2);
  tft.print(score);
}

void updateOLEDDisplay() {
  // HOOK A JÖVŐBELI SSD1315 OLED KIJELZŐHÖZ
  // Ha bekötöd az OLED-et, ide jön az a kód, ami kiküldi rá pl. a SCORE-t vagy a NEXT elemet.
  // SSD1315 I2C címe általában: 0x3C
}

void renderGrid() {
  for (int y = 0; y < GRID_H; y++) {
    for (int x = 0; x < GRID_W; x++) {
      drawBlock(x, y, SHAPE_COLORS[grid[y][x]]);
    }
  }
}

void drawActivePiece(bool erase = false) {
  for (int py = 0; py < 4; py++) {
    for (int px = 0; px < 4; px++) {
      if (currentPiece[py][px]) {
        int gx = pieceX + px;
        int gy = pieceY + py;
        if (gy >= 0) {
          drawBlock(gx, gy, erase ? COLOR_BG : SHAPE_COLORS[currentShape + 1]);
        }
      }
    }
  }
}

// ==========================================
// 3. LOGIC & COLLISIONS (Játékmotor)
// ==========================================
void spawnPiece() {
  currentShape = random(0, 7);
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      currentPiece[i][j] = SHAPES[currentShape][i][j];
    }
  }
  pieceX = 3;
  pieceY = 0;

  // Ha lerakáskor azonnal ütközik -> Game Over
  if (checkCollision(pieceX, pieceY, currentPiece)) {
    gameOver = true;
    playSound(4);
    tft.setCursor(140, 150);
    tft.setTextColor(ILI9341_RED);
    tft.setTextSize(2);
    tft.print("GAME");
    tft.setCursor(140, 170);
    tft.print("OVER!");
  }
}

bool checkCollision(int nx, int ny, byte piece[4][4]) {
  for (int py = 0; py < 4; py++) {
    for (int px = 0; px < 4; px++) {
      if (piece[py][px]) {
        int gx = nx + px;
        int gy = ny + py;

        if (gx < 0 || gx >= GRID_W || gy >= GRID_H) return true; // Fal / Alj
        if (gy >= 0 && grid[gy][gx] != 0) return true;           // MÁS BLOKK
      }
    }
  }
  return false;
}

void lockPiece() {
  for (int py = 0; py < 4; py++) {
    for (int px = 0; px < 4; px++) {
      if (currentPiece[py][px]) {
        grid[pieceY + py][pieceX + px] = currentShape + 1;
      }
    }
  }
  playSound(2);
  checkLines();
  spawnPiece();
}

void checkLines() {
  int linesCleared = 0;
  for (int y = GRID_H - 1; y >= 0; y--) {
    bool full = true;
    for (int x = 0; x < GRID_W; x++) {
      if (grid[y][x] == 0) {
        full = false;
        break;
      }
    }

    if (full) {
      linesCleared++;
      for (int moveY = y; moveY > 0; moveY--) {
        for (int x = 0; x < GRID_W; x++) {
          grid[moveY][x] = grid[moveY - 1][x];
        }
      }
      for (int x = 0; x < GRID_W; x++) grid[0][x] = 0;
      y++; // Újraellenőrizzük ugyanazt a sort
    }
  }

  if (linesCleared > 0) {
    score += linesCleared * 100;
    playSound(3);
    renderGrid();
    drawUI();
    updateOLEDDisplay(); // OLED frissítése pontszerzéskor
  }
}

// ==========================================
// 4. SETUP & MAIN LOOP
// ==========================================
void setup() {
  Serial.begin(9600);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);

  // TFT Indítás
  tft.begin();
  tft.setRotation(0);
  tft.fillScreen(COLOR_BG);

  // LIS3DHTR Gyorsulásmérő Indítás
  lis.begin(Wire);
  lis.setOutputDataRate(LIS3DHTR_DATARATE_25HZ);
  lis.setFullScaleRange(LIS3DHTR_RANGE_2G);

  randomSeed(analogRead(0));
  drawUI();
  spawnPiece();
}

void loop() {
  if (gameOver) return;

  // --- A. BEMENETEK KEZELÉSE (INPUT) ---
  float ax = lis.getAccelerationX();
  bool buttonDown = (digitalRead(BUTTON_PIN) == LOW);

  // Gyorsulásmérő dőlés szűrése (X tengely)
  if (millis() - lastMoveTime > moveInterval) {
    if (ax > 0.30) { // Jobbra dőlés
      drawActivePiece(true);
      if (!checkCollision(pieceX + 1, pieceY, currentPiece)) {
        pieceX++;
        playSound(1);
      }
      drawActivePiece();
      lastMoveTime = millis();
    } 
    else if (ax < -0.30) { // Balra dőlés
      drawActivePiece(true);
      if (!checkCollision(pieceX - 1, pieceY, currentPiece)) {
        pieceX--;
        playSound(1);
      }
      drawActivePiece();
      lastMoveTime = millis();
    }
  }

  // --- B. "LE" GOMB KEZELÉSE ---
  int currentDropInterval = buttonDown ? 50 : dropInterval; // Ha nyomva van a gomb, gyorsul az esés

  // --- C. AUTOMATIKUS ESÉS (GAME LOOP) ---
  if (millis() - lastDropTime > currentDropInterval) {
    drawActivePiece(true);

    if (!checkCollision(pieceX, pieceY + 1, currentPiece)) {
      pieceY++;
    } else {
      drawActivePiece();
      lockPiece();
    }

    drawActivePiece();
    lastDropTime = millis();
  }
}