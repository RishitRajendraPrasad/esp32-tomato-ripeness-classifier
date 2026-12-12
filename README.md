# Tomato Ripeness Classifier (ESP32)

Classifies tomatoes as ripe, unripe or in-between using an ESP32 and an Adafruit TCS34725 colour sensor.

## Features
- Self-calibration with an empty tray, a green tomato and a red tomato
- Calibration saved to flash, so it survives power-off
- Averages 15 readings per tomato
- Keeps a count of each category

## Wiring
| TCS34725 | ESP32 |
|---|---|
| VIN | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

## How to run
1. Install the **Adafruit TCS34725** library in Arduino IDE.
2. Upload the sketch to the ESP32.
3. Open Serial Monitor at 115200 baud with line ending "New Line".
4. Send `e` with an empty tray, `g` with a green tomato, then `r` with a red tomato.
5. Place a tomato in the tray to classify it.

Send `p` to print settings or `x` to erase calibration.

## How it works
The sketch uses the red-to-green (R/G) ratio. Higher values mean riper fruit, and readings between the two thresholds are marked "reject".

## Future improvements
- Add a servo to sort tomatoes into bins
- Shield the sensor from outside light
