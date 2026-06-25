/* =====================================================================
   PT100 Temperature Monitor  —  Arduino Uno   (FINAL, working)
   - Sensor:  PT100 RTD (3-wire) via a 7Semi MAX31865 board (SPI)
   - Display: 0.96" SSD1306 OLED, 128x64 (I2C)

   Libraries (Tools -> Manage Libraries..., install each):
       Adafruit MAX31865 library / Adafruit SSD1306 / Adafruit GFX Library

   Wiring:
     MAX31865 -> Uno :  VIN=5V  GND=GND  SCK=D13  SDO=D12  SDI=D11  CS=D10
     OLED     -> Uno :  VCC=5V  GND=GND  SCL=A5   SDA=A4
     PT100 (3-wire)  :  matched pair (~0 ohm) -> F+ and RTD+ ,
                        single wire -> RTD- ,  FORCE- empty
     Board jumpers   :  2/3 WIRE closed, and 2/4-3 set to 3

   Serial Monitor at 9600 baud. Type anything + Enter to stop.
   ===================================================================== */

#include <SPI.h>
#include <Wire.h>
#include <Adafruit_MAX31865.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_MAX31865 rtd = Adafruit_MAX31865(10);   // CS = D10

#define RREF      4300.0   // this board's reference resistor measured ~4300 ohm
#define RNOMINAL  100.0    // PT100 element = 100 ohm at 0 C

#define SCREEN_W  128
#define SCREEN_H  64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

#define FAULT_LIMIT 5      // faults in a row before showing FAULT on screen

float   lastGoodTemp = 0;
bool    haveGood     = false;
uint8_t faultRun     = 0;

void setup() {
  Serial.begin(9600);
  rtd.begin(MAX31865_3WIRE);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("OLED not found - check wiring / try address 0x3D"));
  }
  display.clearDisplay();
  display.display();
}

void loop() {
  // type anything + Enter in the Serial Monitor to halt
  if (Serial.available()) {
    while (Serial.available()) Serial.read();
    Serial.println(F("Program stopped. Press RESET to run again."));
    showMessage("STOPPED", "");
    while (true) { ; }
  }

  float temp = rtd.temperature(RNOMINAL, RREF);
  uint8_t fault = rtd.readFault();

  if (fault) {
    rtd.clearFault();
    faultRun++;

    if (faultRun == 1) {     // print fault details only once
      Serial.print(F("RTD fault 0x")); Serial.println(fault, HEX);
      if (fault & MAX31865_FAULT_HIGHTHRESH) Serial.println(F("  RTD high / open wire"));
      if (fault & MAX31865_FAULT_LOWTHRESH)  Serial.println(F("  RTD low / shorted"));
      if (fault & MAX31865_FAULT_REFINLOW)   Serial.println(F("  REFIN- low"));
      if (fault & MAX31865_FAULT_RTDINLOW)   Serial.println(F("  RTDIN- low"));
    }

    if (faultRun >= FAULT_LIMIT) {
      showMessage("SENSOR", "FAULT");
    } else if (haveGood) {
      showTemp(lastGoodTemp);            // brief glitch = hold last reading
    }
    delay(500);
    return;
  }

  // ---- good reading ----
  if (faultRun > 0) {
    Serial.println(F("Sensor recovered."));
    faultRun = 0;
  }
  lastGoodTemp = temp;
  haveGood = true;

  Serial.print(F("Temperature: "));
  Serial.print(temp, 2);
  Serial.println(F(" C"));

  showTemp(temp);
  delay(1000);
}

// draw a temperature reading on the OLED
void showTemp(float t) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("PT100 temperature"));

  display.setTextSize(3);
  display.setCursor(0, 26);
  display.print(t, 1);

  display.setTextSize(2);
  display.cp437(true);
  display.write(248);          // degree symbol
  display.print(F("C"));

  display.display();
}

// draw a two-line status message
void showMessage(const char* a, const char* b) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 12); display.println(a);
  display.setCursor(0, 36); display.println(b);
  display.display();
}