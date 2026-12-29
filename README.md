# Math Alarm Clock (Freenove ESP32-S3)

An alarm clock that only stops ringing when you solve a math problem on the keypad.

- 16x2 LCD shows the time in 12-hour format and the alarm time.
- You set the alarm on the device with the 4x4 keypad. It is saved in flash, so it survives power loss.
- When the alarm goes off, the buzzer beeps (faster and faster) and the LCD shows a problem like `(17+8)×6-34`.
- A wrong answer shows the correct answer (`Wrong! Ans: 116`), then gives you a new problem. The buzzer keeps going.
- Problems are "hard": 4 numbers, 3 operations, brackets that change the answer, and a whole-number answer from 1 to 999.
- Time comes from the internet over WiFi (US Eastern, daylight saving handled automatically). Without WiFi you can set the clock by hand.
- After the first upload it runs from any USB phone charger or power bank.

## Parts

| Part | Notes |
|---|---|
| Freenove ESP32-S3 board | The camera can stay attached. No camera pins are used. |
| LCD1602 with I2C backpack | The LCD with a small board on the back that has 4 pins: GND, VCC, SDA, SCL. |
| 4x4 membrane keypad | Flat keypad with a ribbon cable ending in 8 pins. |
| Active buzzer | See "Finding the buzzer" below. |
| S8050 NPN transistor | Small black half-cylinder with 3 legs. |
| 1 kΩ resistor | Bands: brown, black, red (4-band) or brown, black, black, brown (5-band). |
| Breadboard and jumper wires | |

### Finding the buzzer

The buzzer is a small black cylinder, about 12 mm across and 9 mm tall, with 2 legs on the bottom.

- The top has a small hole in the middle. A new buzzer often has a white or yellow sticker over the top. You can peel it off for a louder sound.
- One leg is longer than the other. The **long leg is +**. There is usually a `+` printed on the top too.
- **Active buzzer** (the one this project expects): the bottom is filled with smooth black material, so you can't see any circuit board. It beeps by itself as soon as it gets power.
- **Passive buzzer**: same shape, but you can see a green circuit board on the bottom. If you only have this one, set `BUZZER_PASSIVE` to `1` in `MathAlarmClock/config.h`.

Quick test: hold the long leg to 5V and the short leg to GND. An active buzzer gives a steady beep. A passive buzzer only clicks.

### Finding the transistor

The kit has two transistors that look the same. Read the text on the flat face: you want **S8050** (NPN), not S8550. With the flat face toward you and the legs pointing down, the legs are **E B C** (emitter, base, collector) from left to right.

## Wiring

Use the pin labels printed on the board, not the position of the pins. If you change any pin, update `MathAlarmClock/config.h`.

### LCD1602 (I2C)

| LCD pin | ESP32-S3 pin |
|---|---|
| GND | GND |
| VCC | 5V |
| SDA | GPIO 14 |
| SCL | GPIO 21 |

### Keypad

Hold the keypad with the keys facing you and the cable at the bottom. The 8 pins are numbered 1 to 8 from left to right. Pins 1-4 are rows, pins 5-8 are columns.

| Keypad pin | ESP32-S3 pin |
|---|---|
| 1 (row 1) | GPIO 42 |
| 2 (row 2) | GPIO 41 |
| 3 (row 3) | GPIO 40 |
| 4 (row 4) | GPIO 39 |
| 5 (col 1) | GPIO 38 |
| 6 (col 2) | GPIO 1 |
| 7 (col 3) | GPIO 47 |
| 8 (col 4) | GPIO 3 |

### Buzzer circuit

The transistor works as a switch so the ESP32 pin doesn't have to power the buzzer directly.

```
GPIO 2 ──[1 kΩ]── B (S8050 middle leg)
                  E (S8050 left leg)  ── GND
                  C (S8050 right leg) ── buzzer short leg (-)
5V ───────────────────────────────────── buzzer long leg (+)
```

## Software setup (one time, on your computer)

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Add ESP32 support: **File > Preferences > Additional boards manager URLs**, paste
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
   Then open **Tools > Board > Boards Manager**, search **esp32** and install **esp32 by Espressif Systems**.
3. Install the libraries from **Tools > Manage Libraries**:
   - **LiquidCrystal I2C** by Frank de Brabander
   - **Keypad** by Mark Stanley and Alexander Brevig
4. Download this repo (green **Code** button > **Download ZIP**) and unzip it.
5. In the `MathAlarmClock` folder, copy `secrets.example.h` to a new file named `secrets.h` and put in your WiFi name and password. This file is ignored by git, so it won't be uploaded anywhere. Skip this step if you don't want WiFi.
6. Open `MathAlarmClock/MathAlarmClock.ino` in the Arduino IDE.
7. Select **Tools > Board > esp32 > ESP32S3 Dev Module** and the board's port under **Tools > Port**.
8. Click **Upload**.

The sketch compiles with esp32 core 4.0.0. The IDE may warn that LiquidCrystal I2C "claims to run on avr". That warning is harmless.

After uploading, unplug from the computer and plug the board into any USB charger.

## Using it

| Screen | Keys |
|---|---|
| Clock | `A` set alarm, `B` alarm on/off, `C` set clock by hand, `D` test the alarm |
| Setting a time | Type 4 digits as HHMM (for example `0630`), `A` switches AM/PM, `*` backspace, `#` save, `D` cancel |
| Ringing | Type the answer, `*` backspace, `#` submit. All other keys are ignored. |

Setting an alarm also turns it on. The alarm repeats every day until you turn it off with `B`.

Problems use normal order of operations: brackets first, then × and ÷, then + and −, left to right.

## Troubleshooting

- **LCD backlight is on but no text:** turn the small blue screw (contrast) on the back of the LCD with a screwdriver.
- **LCD shows nothing at all:** check SDA/SCL. The Arduino Serial Monitor (115200 baud) prints the LCD address it found.
- **Wrong keys come up:** the keypad cable might be reversed. Flip the 8 wires, or change the pin order in `config.h`. The Serial Monitor prints every key press.
- **Stuck on "Connecting WiFi":** check `secrets.h`. The ESP32 only supports 2.4 GHz WiFi.

## Tests

The problem generator is plain C++ and has tests that run on a computer:

```
cd test
g++ -std=c++17 -I../MathAlarmClock test_math_problem.cpp ../MathAlarmClock/math_problem.cpp -o t && ./t
```
