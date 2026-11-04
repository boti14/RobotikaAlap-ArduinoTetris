#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino_SensorKit.h>

// --- HARDVER KONFIGURÁCIÓ ---
#define TFT_CS     10
#define TFT_DC      9
#define BUTTON_PIN  4   // D4 gomb
#define BUZZER_PIN  5   

// ILI9341 TFT Kijelző (240x320)
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC);

// --- TETRIS JÁTÉKTÉR MÉRETEK ---
#define GRID_W 10
#define GRID_H 20
#define BLOCK_SIZE 12 
#define OFFSET_X 10
#define OFFSET_Y 10

// Színek (RGB565)
#define COLOR_BG        ILI9341_BLACK
#define COLOR_GRID      0x2104 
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

const byte SHAPES[7][4][4] = {
  {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}}, // I
  {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // J
  {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // L
  {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}, // O
  {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}, // S
  {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // T
  {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}  // Z
};

byte grid[GRID_H][GRID_W] = {0};
int currentShape = 0;
byte currentPiece[4][4];
int pieceX = 3;
int pieceY = 0;

unsigned long lastDropTime = 0;
int dropInterval = 500; 
long score = 0;
bool gameOver = false;

unsigned long lastMoveTime = 0;
const int moveInterval = 150; 

// Biztosíték a gomb többszörös lenyomásához
bool buttonWasReleased = true; 

void playSound(int type) {
  switch (type) {
    case 1: tone(BUZZER_PIN, 600, 30); break;  
    case 2: tone(BUZZER_PIN, 900, 50); break;  
    case 3:                                    
      tone(BUZZER_PIN, 523, 80); delay(80);
      tone(BUZZER_PIN, 659, 120);
      break;
    case 4: tone(BUZZER_PIN, 150, 400); break; 
  }
}

void drawBlock(int x, int y, uint16_t color) {
  int screenX = OFFSET_X + (x * BLOCK_SIZE);
  int screenY = OFFSET_Y + (y * BLOCK_SIZE);
  tft.fillRect(screenX, screenY, BLOCK_SIZE - 1, BLOCK_SIZE - 1, color);
}

void drawUI() {
  tft.drawRect(OFFSET_X - 2, OFFSET_Y - 2, (GRID_W * BLOCK_SIZE) + 4, (GRID_H * BLOCK_SIZE) + 4, COLOR_GRID);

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

bool checkCollision(int nx, int ny, byte piece[4][4]) {
  for (int py = 0; py < 4; py++) {
    for (int px = 0; px < 4; px++) {
      if (piece[py][px]) {
        int gx = nx + px;
        int gy = ny + py;

        if (gx < 0 || gx >= GRID_W || gy >= GRID_H) return true;
        if (gy >= 0 && grid[gy][gx] != 0) return true;
      }
    }
  }
  return false;
}

void spawnPiece() {
  currentShape = random(0, 7);
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      currentPiece[i][j] = SHAPES[currentShape][i][j];
    }
  }
  pieceX = 3;
  pieceY = 0;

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

void rotatePiece() {
  byte temp[4][4];
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      temp[i][j] = currentPiece[i][j];
    }
  }

  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      currentPiece[i][j] = temp[3 - j][i];
    }
  }

  if (checkCollision(pieceX, pieceY, currentPiece)) {
    for (int i = 0; i < 4; i++) {
      for (int j = 0; j < 4; j++) {
        currentPiece[i][j] = temp[i][j];
      }
    }
  } else {
    playSound(1); 
  }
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
      y++; 
    }
  }

  if (linesCleared > 0) {
    score += linesCleared * 100;
    playSound(3);
    renderGrid();
    drawUI();
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(BUTTON_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  tft.begin();
  tft.setRotation(2); 
  tft.fillScreen(COLOR_BG);

  Accelerometer.begin();

  randomSeed(analogRead(0));
  drawUI();
  spawnPiece();
}

void loop() {
  if (gameOver) return;

  // --- 1. D4 GOMB TÖBBCSOPORTOS KEZELÉSE (Elengedés figyeléssel) ---
  bool currentButtonState = (digitalRead(BUTTON_PIN) == HIGH);

  if (currentButtonState && buttonWasReleased) {
    drawActivePiece(true);
    rotatePiece();
    drawActivePiece();
    buttonWasReleased = false; // Letiltjuk, amíg el nem engeded
  } 
  else if (!currentButtonState) {
    buttonWasReleased = true; // Ha elengedték (LOW), újra engedélyezzük a lenyomást
  }

  // --- 2. DŐLÉS ALAPÚ MOZGÁS ---
  float ay = Accelerometer.readY(); 
  if (millis() - lastMoveTime > moveInterval) {
    if (ay > 0.25) { 
      drawActivePiece(true);
      if (!checkCollision(pieceX - 1, pieceY, currentPiece)) { 
        pieceX--;
      }
      drawActivePiece();
      lastMoveTime = millis();
    } 
    else if (ay < -0.25) { 
      drawActivePiece(true);
      if (!checkCollision(pieceX + 1, pieceY, currentPiece)) { 
        pieceX++;
      }
      drawActivePiece();
      lastMoveTime = millis();
    }
  }

  // --- 3. AUTOMATIKUS ESÉS ---
  if (millis() - lastDropTime > dropInterval) {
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