// FINAL: Tomato ripeness classifier with self-calibration (ESP32 + TCS34725 only)
// Wiring: VIN->3V3, GND->GND, SDA->GPIO21, SCL->GPIO22
// Serial Monitor: 115200 baud, line ending "New Line". Type a letter in the box and press Enter.
//
// FIRST-TIME SETUP (about 3 minutes), tomato positions fixed in the tray:
//   1. Empty tray      -> type  e
//   2. Green tomato    -> type  g
//   3. Red tomato      -> type  r
// The sketch calculates the thresholds, saves them to flash (kept after power-off) and starts sorting.
// Other commands:  p = print settings   x = erase saved settings and recalibrate

#include <Wire.h>
#include <Preferences.h>
#include "Adafruit_TCS34725.h"

Adafruit_TCS34725 tcs = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);
Preferences prefs;

// Active thresholds (defaults are only used until you teach the sketch)
float presentClear = 120;   // Clear at or above this = tomato in tray
float unripeMax    = 1.10;  // R/G at or below this -> UNRIPE
float ripeMin      = 1.80;  // R/G at or above this -> RIPE; in between -> REJECT
bool  calibrated   = false;

// Values recorded while teaching
float emptyClear = -1, greenRatio = -1, greenClear = -1, redRatio = -1, redClear = -1;

const int SETTLE_MS = 1000;
int countUnripe = 0, countRipe = 0, countReject = 0, total = 0;
bool handled = false;
unsigned long lastLive = 0;

// Average 15 readings -> R/G ratio and Clear
void takeAverage(float &ratio, float &clearAvg) {
  float sR = 0, sG = 0, sC = 0;
  const int N = 15;
  for (int i = 0; i < N; i++) {
    uint16_t r, g, b, c;
    tcs.getRawData(&r, &g, &b, &c);
    sR += r; sG += g; sC += c;
    delay(60);
  }
  ratio = (sG > 0) ? sR / sG : 0;
  clearAvg = sC / N;
}

void printSettings() {
  Serial.println("--- Current settings ---");
  Serial.print("Tomato present when Clear >= "); Serial.println(presentClear, 0);
  Serial.print("UNRIPE when R/G <= "); Serial.println(unripeMax, 2);
  Serial.print("RIPE when R/G >= "); Serial.println(ripeMin, 2);
  Serial.println(calibrated ? "Status: calibrated and saved" : "Status: NOT calibrated yet");
}

void tryComputeThresholds() {
  if (emptyClear < 0 || greenRatio < 0 || redRatio < 0) {
    Serial.print("Still needed:");
    if (emptyClear < 0) Serial.print("  e (empty tray)");
    if (greenRatio < 0) Serial.print("  g (green tomato)");
    if (redRatio < 0)   Serial.print("  r (red tomato)");
    Serial.println();
    return;
  }

  float gap = redRatio - greenRatio;
  if (gap < 0.3) {
    Serial.println("WARNING: green and red readings are too close (or swapped). Check that you used");
    Serial.println("the right tomatoes, the same distance, and that outside light is blocked. Re-record g and r.");
    return;
  }

  float minTomatoClear = min(greenClear, redClear);
  if (minTomatoClear <= emptyClear + 10) {
    Serial.println("WARNING: a tomato reads almost the same brightness as the empty tray.");
    Serial.println("Move the tomato closer to the sensor LED or re-record e, g and r.");
    return;
  }

  unripeMax    = greenRatio + 0.3 * gap;   // lower 30% of the gap = unripe
  ripeMin      = redRatio   - 0.3 * gap;   // upper 30% of the gap = ripe; middle 40% = reject
  presentClear = emptyClear + 0.4 * (minTomatoClear - emptyClear);
  calibrated   = true;

  prefs.putFloat("pc", presentClear);
  prefs.putFloat("um", unripeMax);
  prefs.putFloat("rm", ripeMin);
  prefs.putBool("cal", true);

  Serial.println("*** Calibration complete and saved ***");
  printSettings();
  Serial.println("Place a tomato in the tray to classify it.");
}

void handleCommand(char ch) {
  float ratio, clr;
  switch (ch) {
    case 'e':
      Serial.println("Recording EMPTY tray... keep it still.");
      takeAverage(ratio, clr);
      emptyClear = clr;
      Serial.print("Empty tray Clear = "); Serial.println(clr, 0);
      tryComputeThresholds();
      break;
    case 'g':
      Serial.println("Recording GREEN tomato... keep it still.");
      takeAverage(ratio, clr);
      greenRatio = ratio; greenClear = clr;
      Serial.print("Green R/G = "); Serial.print(ratio, 2);
      Serial.print("  Clear = "); Serial.println(clr, 0);
      tryComputeThresholds();
      break;
    case 'r':
      Serial.println("Recording RED tomato... keep it still.");
      takeAverage(ratio, clr);
      redRatio = ratio; redClear = clr;
      Serial.print("Red R/G = "); Serial.print(ratio, 2);
      Serial.print("  Clear = "); Serial.println(clr, 0);
      tryComputeThresholds();
      break;
    case 'p':
      printSettings();
      break;
    case 'x':
      prefs.clear();
      calibrated = false;
      emptyClear = greenRatio = greenClear = redRatio = redClear = -1;
      Serial.println("Saved settings erased. Teach again: e (empty), g (green), r (red).");
      break;
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  if (!tcs.begin()) {
    Serial.println("Color sensor NOT found. Check SDA/SCL/VIN/GND wiring.");
    while (true) delay(100);
  }

  prefs.begin("tomato", false);
  calibrated = prefs.getBool("cal", false);
  if (calibrated) {
    presentClear = prefs.getFloat("pc", presentClear);
    unripeMax    = prefs.getFloat("um", unripeMax);
    ripeMin      = prefs.getFloat("rm", ripeMin);
    Serial.println("Loaded saved calibration.");
    printSettings();
    Serial.println("Place a tomato in the tray.");
  } else {
    Serial.println("NOT calibrated yet. Steps (type the letter, press Enter):");
    Serial.println("  1) Empty tray -> e");
    Serial.println("  2) Green tomato -> g");
    Serial.println("  3) Red tomato -> r");
  }
}

void loop() {
  // Handle typed commands
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r' || ch == ' ') continue;
    handleCommand(ch);
  }

  uint16_t r, g, b, c;
  tcs.getRawData(&r, &g, &b, &c);

  // Before calibration: show live readings so you can see what the sensor sees
  if (!calibrated) {
    if (millis() - lastLive > 1000) {
      lastLive = millis();
      float ratio = (g > 0) ? (float)r / g : 0;
      Serial.print("live  Clear:"); Serial.print(c);
      Serial.print("  R/G:"); Serial.println(ratio, 2);
    }
    delay(50);
    return;
  }

  // Tray empty: get ready for the next tomato
  if (c < presentClear) {
    handled = false;
    delay(100);
    return;
  }

  if (handled) { delay(100); return; }   // wait until tomato is removed

  // New tomato: settle, then average
  delay(SETTLE_MS);
  float ratio, avgC;
  takeAverage(ratio, avgC);
  if (avgC < presentClear) return;       // tomato removed while settling

  const char* label;
  if (ratio >= ripeMin) {
    label = "RIPE";   countRipe++;
  } else if (ratio <= unripeMax) {
    label = "UNRIPE"; countUnripe++;
  } else {
    label = "REJECT (in-between)"; countReject++;
  }
  total++;
  handled = true;

  Serial.println("-----------------------------");
  Serial.print("Tomato #"); Serial.print(total);
  Serial.print("   R/G = "); Serial.print(ratio, 2);
  Serial.print("   Clear = "); Serial.println(avgC, 0);
  Serial.print("RESULT: "); Serial.println(label);
  Serial.print("Totals -> Ripe: "); Serial.print(countRipe);
  Serial.print("  Unripe: "); Serial.print(countUnripe);
  Serial.print("  Reject: "); Serial.println(countReject);
  Serial.println("Remove the fruit and place the next one.");
}