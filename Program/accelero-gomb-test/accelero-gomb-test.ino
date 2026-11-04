#include <Wire.h>
#include "LIS3DHTR.h"

// --- PINEK (A hivatalos Arduino Sensor Kit kiosztás) ---
#define BUTTON_PIN 4   // A gomb fixen a D4-es pinen van
#define BUZZER_PIN 5   // A buzzer a D5-ös pinen van

// Gyorsulásmérő példányosítása I2C-re
LIS3DHTR<TwoWire> lis;

void setup() {
  Serial.begin(9600);
  while (!Serial); // Vár a Serial Monitor megnyitására

  // Pinek konfigurálása
  pinMode(BUTTON_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  Serial.println("--- D4 GOMB ÉS GYORSULÁSMÉRŐ TESZT ---");

  // 1. I2C busz indítása
  Wire.begin();
  
  // 2. Csatlakozás a LIS3DHTR gyorsulásmérőhöz
  lis.begin(Wire, 0x19);
  delay(100);

  if (!lis.isConnection()) {
    lis.begin(Wire, 0x18);
    delay(100);
  }

  if (!lis.isConnection()) {
    Serial.println("HIBA: A LIS3DHTR gyorsulásmérő nem elérhető!");
  } else {
    Serial.println("Siker: LIS3DHTR gyorsulásmérő online!");
  }

  lis.setOutputDataRate(LIS3DHTR_DATARATE_25HZ);
  lis.setFullScaleRange(LIS3DHTR_RANGE_2G);
  
  Serial.println("Kész! Nyomd meg a D4-es gombot:\n");
}

void loop() {
  // Olvassuk a D4-es pin nyers értékét
  int rawButtonState = digitalRead(BUTTON_PIN);

  // HA EGYFOLYTÁBAN SZÓL: próbáld meg megváltoztatni a feltételt 
  // erre: (rawButtonState == LOW) - azaz írd át a == HIGH-t == LOW-ra!
  bool buttonPressed = (rawButtonState == HIGH); 

  // Hangvezérlés
  if (buttonPressed) {
    tone(BUZZER_PIN, 1000); // Hang szól, amíg nyomva tartod
  } else {
    noTone(BUZZER_PIN);     // Azonnal elhallgat, ha elengeded
  }

  // Gyorsulásmérő olvasása
  if (lis.isConnection()) {
    float ax = lis.getAccelerationX();
    float ay = lis.getAccelerationY();
    float az = lis.getAccelerationZ();

    Serial.print("X: "); Serial.print(ax, 2);
    Serial.print(" g  |  Y: "); Serial.print(ay, 2);
    Serial.print(" g  |  Z: "); Serial.print(az, 2);
    Serial.print(" g");
  } else {
    Serial.print("Gyorsulásmérő hiba!");
  }

  // Gomb állapot kiírása a Serial Monitorra
  Serial.print("  ||  Nyers D4: ");
  Serial.print(rawButtonState);
  if (buttonPressed) {
    Serial.println(" -> LENYOMVA [HANG SZÓL]");
  } else {
    Serial.println(" -> FEL [CSEND]");
  }

  delay(100);
}