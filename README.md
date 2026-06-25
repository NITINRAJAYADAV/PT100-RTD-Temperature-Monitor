# PT100 RTD Temperature Monitor — Arduino Uno

A real-time precision temperature monitoring system using a **PT100 platinum RTD sensor**, **MAX31865 signal conditioning IC**, and a **0.96" OLED display**, built on an **Arduino Uno**.

Reads industrial-grade temperature data over SPI and displays it on an I2C OLED with fault detection and glitch tolerance.

---

## Features

- Real-time temperature display on 0.96" OLED (updates every second)
- Serial Monitor output at 9600 baud for logging / debugging
- 3-wire RTD lead compensation (cancels cable resistance error)
- Fault detection with human-readable error codes
- Glitch tolerance — holds last good reading through brief sensor dropouts
- Stop command via Serial Monitor (type anything + Enter)
- Callendar-Van Dusen conversion for accurate readings across full range

---

## Hardware Required

| Component | Specification | Notes |
|-----------|--------------|-------|
| Arduino Uno | ATmega328P | Any Uno-compatible board works |
| MAX31865 RTD Board | 7Semi or Adafruit | Check your reference resistor (see below) |
| PT100 RTD Probe | 3-wire, Class A | 7Semi JUMO PCA 1.2003.1EG or similar |
| 0.96" OLED Display | SSD1306, 128x64, I2C | Most common modules work |
| Jumper Wires | Female-to-male | ~10 wires |
| USB Cable | Type A to Type B | For programming and serial monitor |

---

## Wiring

### MAX31865 → Arduino Uno (SPI)

| MAX31865 Pin | Arduino Uno Pin | Pin Type |
|--------------|-----------------|----------|
| VIN | 5V | Power |
| GND | GND | Power |
| SCK | D13 | Digital (SPI Clock) |
| SDO | D12 | Digital (SPI MISO) |
| SDI | D11 | Digital (SPI MOSI) |
| CS | D10 | Digital (SPI Chip Select) |

### OLED Display → Arduino Uno (I2C)

| OLED Pin | Arduino Uno Pin | Pin Type |
|----------|-----------------|----------|
| VCC | 5V | Power |
| GND | GND | Power |
| SCL | A5 | Analog (I2C Clock) |
| SDA | A4 | Analog (I2C Data) |

### PT100 Probe → MAX31865 (3-Wire)

**Important:** Do NOT go by wire colour alone. Use a multimeter to find the matched pair.

**How to identify the wires:**

Disconnect all three wires and measure resistance between each pair:

| Measurement | Expected Reading | Meaning |
|-------------|-----------------|---------|
| Wire A ↔ Wire B | ~110 Ω | Through the element |
| Wire A ↔ Wire C | ~110 Ω | Through the element |
| Wire B ↔ Wire C | ~0–2 Ω | **Matched pair found** |

The two wires that read ~0 Ω are the matched pair. The remaining wire is the single.

| Wire | MAX31865 Terminal |
|------|-------------------|
| Matched pair — wire 1 | FORCE+ (F+) |
| Matched pair — wire 2 | RTD+ (R+) |
| Single wire | RTD− (R−) |
| — | FORCE− (F−) leave empty |

---

## Board Configuration (Solder Jumpers)

The MAX31865 board has solder jumpers on the back that **must** be set for 3-wire mode. This is a hardware change — the code alone is not enough.

| Jumper | Setting for 3-Wire |
|--------|--------------------|
| 2/4 ↔ 3 selector | Solder bridge on **3** side (cut trace to 2/4 if needed) |
| 2/3 WIRE | **Closed** (bridged with solder) |

**How to verify with a multimeter (continuity mode):**

- Centre pad ↔ 3 pad → should beep (connected)
- Centre pad ↔ 2/4 pad → should NOT beep (disconnected)
- 2/3 WIRE pads → should beep (connected)

---

## Reference Resistor (RREF) — Critical Setting

The MAX31865 board has a reference resistor (labeled REF on the PCB). The `RREF` value in the code **must match** this physical resistor, or all readings will be wrong.

| REF Resistor Marking | Actual Value | Board Type | RREF in Code |
|----------------------|-------------|------------|-------------|
| 430 | 430 Ω | PT100 board | 430.0 |
| 4300 or 4301 | 4300 Ω | PT1000 board | 4300.0 |

**How to check:** With the board powered off, measure across the REF resistor with a multimeter.

This project uses a **7Semi MAX31865 board with a 4300 Ω reference resistor** paired with a **PT100 element**, so:

```cpp
#define RREF      4300.0   // measured value of the reference resistor
#define RNOMINAL  100.0    // PT100 = 100 ohm at 0°C
```

**Note:** A 4300 Ω reference with a PT100 element works correctly but with slightly reduced resolution (~0.3°C instead of ~0.03°C). For maximum precision, use a board with a 430 Ω reference resistor.

---

## Software Setup

### 1. Install Arduino IDE

Download from [arduino.cc](https://www.arduino.cc/en/software) (macOS, Windows, or Linux).

### 2. Install Libraries

In the Arduino IDE: `Tools` → `Manage Libraries...`

Search and install each:

| Library | Author |
|---------|--------|
| Adafruit MAX31865 library | Adafruit |
| Adafruit SSD1306 | Adafruit |
| Adafruit GFX Library | Adafruit |

If prompted to install dependencies, click "Install all".

### 3. Upload

1. Connect the Arduino Uno via USB
2. Open `pt100_oled_monitor.ino`
3. Set `Tools` → `Board` → **Arduino Uno**
4. Set `Tools` → `Port` → select your Uno's port
5. Click **Upload** (arrow button)
6. Open `Tools` → `Serial Monitor` → set to **9600 baud**

---

## Code

```cpp
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_MAX31865.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_MAX31865 rtd = Adafruit_MAX31865(10);   // CS = D10

#define RREF      4300.0   // reference resistor on this board
#define RNOMINAL  100.0    // PT100 = 100 ohm at 0 C

#define SCREEN_W  128
#define SCREEN_H  64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

#define FAULT_LIMIT 5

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

    if (faultRun == 1) {
      Serial.print(F("RTD fault 0x")); Serial.println(fault, HEX);
      if (fault & MAX31865_FAULT_HIGHTHRESH) Serial.println(F("  RTD high / open wire"));
      if (fault & MAX31865_FAULT_LOWTHRESH)  Serial.println(F("  RTD low / shorted"));
      if (fault & MAX31865_FAULT_REFINLOW)   Serial.println(F("  REFIN- low"));
      if (fault & MAX31865_FAULT_RTDINLOW)   Serial.println(F("  RTDIN- low"));
    }

    if (faultRun >= FAULT_LIMIT) {
      showMessage("SENSOR", "FAULT");
    } else if (haveGood) {
      showTemp(lastGoodTemp);
    }
    delay(500);
    return;
  }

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
  display.write(248);
  display.print(F("C"));

  display.display();
}

void showMessage(const char* a, const char* b) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 12); display.println(a);
  display.setCursor(0, 36); display.println(b);
  display.display();
}
```

---

## Troubleshooting

| Symptom | Cause | Fix |
|---------|-------|-----|
| `RTD fault 0x68` (RTD low + REFIN- low + RTDIN- low) | Sense lines open / floating | Check probe wires are firmly clamped in terminals. Verify 3-wire jumpers are set. |
| `RTD fault 0x40` (RTD low / shorted) | Wire contact issue or wrong pairing | Re-measure wire pairs with multimeter. Reseat terminals. |
| Temperature reads −217°C (steady) | RREF mismatch — code says 430 but board has 4300Ω (or vice versa) | Measure the REF resistor and match `RREF` in code. |
| Temperature reads −241°C (steady) | Chip seeing ~0 Ω — near-open circuit | One or more wires not making contact. Check screw terminals. |
| OLED stays blank | Wrong I2C address or wiring | Try changing `OLED_ADDR` to `0x3D`. Check SDA/SCL not swapped. |
| Reading fluctuates wildly | Electrical noise | Keep sensor cable away from power lines. Code uses 50Hz filter by default. |
| Reads a few degrees off vs reference thermometer | Normal for 4300Ω ref with PT100 | For better precision, use a board with 430Ω reference resistor. |

---

## Fault Code Reference

| Code | Flags Set | Typical Cause |
|------|-----------|---------------|
| 0x68 | RTD low + REFIN- low + RTDIN- low | Open/disconnected sense line, or wrong wire-mode jumper |
| 0x40 | RTD low threshold | Wire contact issue, wrong wire pairing, or near-short |
| 0x20 | REFIN- low | Reference input open — check board jumper or REF resistor |
| 0x10 | RTDIN- low | RTD input floating — probe not connected |
| 0x80 | RTD high threshold | RTD open circuit or reading above range |
| 0x04 | Over/under voltage | Power supply issue |

---

## How It Works

1. The **PT100 platinum RTD** changes resistance with temperature (~0.385 Ω/°C around 100 Ω at 0°C)
2. The **MAX31865** drives a precise current through the RTD, measures the voltage, and converts it to a 15-bit digital value over **SPI**
3. The **3-wire configuration** lets the chip measure and cancel the resistance of the 1-meter cable
4. The **Arduino Uno** reads the raw value, converts it to °C using the Callendar-Van Dusen equation, and displays it
5. The **SSD1306 OLED** shows the temperature in large digits over **I2C**

---

## Project Structure

```
pt100-temperature-monitor/
├── pt100_oled_monitor.ino    # Main Arduino sketch
├── README.md                 # This file
└── images/                   # Project photos (add your own)
    ├── full_setup.jpg
    ├── oled_reading.jpg
    └── wiring_closeup.jpg
```

---

## Future Improvements

- **WiFi connectivity** — swap Uno for ESP32, push data to a cloud dashboard
- **Data logging** — log to SD card with timestamps for long-term monitoring
- **Threshold alerts** — buzzer or LED when temperature exceeds a set limit
- **Multi-sensor** — read 2+ PT100 probes simultaneously
- **3D-printed enclosure** — for a finished, deployable device
- **Calibration routine** — ice-point and boiling-point calibration stored in EEPROM

---

## Components Used

- [7Semi PT100 RTD 3-Wire Temperature Sensor Probe](https://robocraze.com/products/pt100-rtd-3-wire-temperature-sensor-probe-1m-range-70-to-300-c-7semi) — JUMO PCA 1.2003.1EG, -70°C to +300°C, Class A
- 7Semi MAX31865 Platinum RTD Converter — 2/3/4 Wire, 4300Ω reference
- 0.96" SSD1306 OLED Display — 128x64, I2C
- Arduino Uno R3

---

## License

MIT License — feel free to use, modify, and share.

---

## Author

**Nitin Yadav**
Product Manager — Embedded Systems & IoT

Built as a hands-on hardware project to deepen understanding of RTD sensor systems, signal conditioning, and embedded firmware. Because PMs who understand solder joints make better product decisions.
