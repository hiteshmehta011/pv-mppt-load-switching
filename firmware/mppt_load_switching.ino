#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_INA219.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
Adafruit_INA219 ina219;

const int firstLoadPin = 2;   // D2
const int lastLoadPin  = 9;   // D9

int loadLevel = 1;            // how many DO pins are ON (1 = only D2, up to 8 = D2..D9)
int direction = 1;            // +1 or -1 perturbation direction
float lastPower = 0;          // previous power measurement
float powerFiltered_mW = 0;
const float alpha = 0.3;      // smoothing factor

unsigned long lastUpdate = 0;
const unsigned long updateInterval = 500; // ms

void setup() {
  for (int pin = firstLoadPin; pin <= lastLoadPin; pin++) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }

  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();

  if (!ina219.begin()) {
    lcd.setCursor(0, 1);
    lcd.print("INA219 not found");
    while (1) { delay(10); }
  }

  // Optional calibration
  // ina219.setCalibration_12V_1A();

  lcd.setCursor(0, 0);
  lcd.print("PO: ");
  lcd.print(loadLevel);

  float initialPower = ina219.getPower_mW();
  powerFiltered_mW = initialPower;

  Serial.begin(9600);
  Serial.println("MPPT system initialized...");
}

void loop() {
  unsigned long now = millis();
  if (now - lastUpdate >= updateInterval) {
    lastUpdate = now;

    // --- Measure power ---
    float powerRaw_mW = ina219.getPower_mW();
    powerFiltered_mW = alpha * powerRaw_mW + (1 - alpha) * powerFiltered_mW;

    // --- Perturb & Observe logic ---
    if (powerFiltered_mW > lastPower) {
      // Power increased → keep same direction
      loadLevel += direction;
    } else {
      // Power decreased → reverse direction
      direction = -direction;
      loadLevel += direction;
    }

    // Bound loadLevel between 1 and total pins
    int totalPins = lastLoadPin - firstLoadPin + 1;
    if (loadLevel < 1) loadLevel = 1;
    if (loadLevel > totalPins) loadLevel = totalPins;

    // --- Drive DO pins to represent load ---
    for (int pin = firstLoadPin; pin <= lastLoadPin; pin++) {
      if (pin < firstLoadPin + loadLevel) {
        digitalWrite(pin, HIGH);  // load engaged
      } else {
        digitalWrite(pin, LOW);   // load disengaged
      }
    }

    // --- Update LCD ---
    lcd.setCursor(0, 0);
    lcd.print("PO: ");
    lcd.print(loadLevel);
    lcd.print("   ");

    lcd.setCursor(0, 1);
    lcd.print("Pwr:");
    lcd.print((int)powerFiltered_mW); // integer mW
    lcd.print("mW   ");

    // --- Serial Monitor ---
    Serial.print("Load Level: ");
    Serial.print(loadLevel);
    Serial.print(" | Power: ");
    Serial.print((int)powerFiltered_mW);
    Serial.println(" mW");

    // Save last power
    lastPower = powerFiltered_mW;
  }
}