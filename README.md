# Math Alarm Clock (Freenove ESP32-S3)

An alarm clock that only stops ringing when you solve a math problem on the keypad.

- 16x2 LCD shows the time in 12-hour format and the alarm time.
- You set the alarm on the device with the 4x4 keypad. It is saved in flash, so it survives power loss.
- When the alarm goes off, the speaker plays your chosen melody on repeat and the LCD shows a problem like `(17+8)×6-34`.
- A wrong answer shows the correct answer (`Wrong! Ans: 116`), then gives you a new problem. The melody keeps playing.
- Problems are "hard": 4 numbers, 3 operations, brackets that change the answer, and a whole-number answer from 1 to 999.
- Time comes from the internet over WiFi (US Eastern, daylight saving handled automatically). Without WiFi you can set the clock by hand.
- 6 built-in melodies to choose from on the keypad, and you can add your own.
- After the first upload it runs from any USB phone charger or power bank.

## Parts

| Part | Notes |
|---|---|
| Freenove ESP32-S3 board | The camera can stay attached. No camera pins are used. |
| LCD1602 with I2C backpack | The LCD with a small board on the back that has 4 pins: GND, VCC, SDA, SCL. |
| 4x4 membrane keypad | Flat keypad with a ribbon cable ending in 8 pins. |
| Speaker | The small round speaker with 2 wires or pins. |
| S8050 NPN transistor | Small black half-cylinder with 3 legs. |
| 1N4001 diode | Small black cylinder with a grey stripe at one end. |
| 10 µF capacitor | Small cylinder (usually blue or black) with a stripe on one side. |
| 1 kΩ resistor | Bands: brown, black, red (4-band) or brown, black, black, brown (5-band). |
| Breadboard and jumper wires | |

### Identifying the small parts

- **Transistor:** the kit has two transistors that look the same. Read the text on the flat face: you want **S8050** (NPN), not S8550. With the flat face toward you and the legs pointing down, the legs are **E B C** (emitter, base, collector) from left to right.
- **Diode:** the end with the grey stripe is the cathode. It must face **5V** (see the circuit below). If it's backwards it shorts 5V through the transistor.
- **Capacitor:** the stripe on the side marks the **−** leg, which is also the shorter leg. The − leg goes to GND.
- **Speaker:** it should never get warm. If it does, unplug the board right away: current is flowing through it all the time, usually because the transistor's right leg (C) is connected to GND.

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

### Speaker circuit

This is based on Freenove's tutorial (Chapter 29, "Play SD card music"), with GPIO 2 instead of GPIO 14. The transistor works as a switch so the ESP32 pin doesn't have to power the speaker directly.

```
GPIO 2 ──[1 kΩ]── B (S8050 middle leg)
                  E (S8050 left leg)  ── GND
                  C (S8050 right leg) ──┬── speaker wire 2
                                        └── diode plain end
5V ───────────────────────────────┬──────── speaker wire 1
                                  └──────── diode striped end
```

The right leg (C) connects **only** to the speaker and the diode. Never connect it to GND: that puts the speaker straight across 5V and it gets very hot.

The speaker works either way round. The board's blue LED is also on GPIO 2, so it flickers while a melody plays.

### LCD power capacitor

Freenove's circuit puts the 10 µF capacitor in the speaker circuit. Here it goes next to the LCD instead, which stops the speaker ticking each time the screen updates:

- **+ leg** (longer) in the same breadboard row as the LCD's VDD/VCC wire
- **− leg** (striped side) in the same row as the LCD's GND wire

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
| Clock | `A` set alarm, `B` alarm on/off, `C` settings, `D` test the alarm |
| Settings | `1` choose ringtone, `2` set the clock by hand, `3` volume, `D` back |
| Volume | `A` louder, `B` quieter, `C` play/stop a preview, `#` save, `D` cancel |
| Choosing a ringtone | `A` next, `B` previous, `C` play/stop a preview, `#` save, `D` cancel |
| Setting a time | Type 4 digits as HHMM (for example `0630`), `A` switches AM/PM, `*` backspace, `#` save, `D` cancel |
| Ringing | Type the answer, `*` backspace, `#` submit. All other keys are ignored. |

Setting an alarm also turns it on. The alarm repeats every day until you turn it off with `B`.

Problems use normal order of operations: brackets first, then × and ÷, then + and −, left to right.

## Ringtones

Built in: Classic Beep, Rising, Ode to Joy, Fur Elise, Mountain King (In the Hall of the Mountain King) and Entertainer.

The melodies are stored as text in the RTTTL format (the old Nokia ringtone format) in `MathAlarmClock/ringtones.h`. To add one:

1. Search the web for "*song name* RTTTL" and copy the text. It looks like `Name:d=4,o=5,b=120:8c6,8e6,4g6,...`.
2. Paste it as a new line in the list in `ringtones.h`, in double quotes with a comma at the end.
3. Upload again, then pick it with `C`, `1`.

The part before the first `:` is the name shown on the LCD (up to 16 characters). Each song can have up to 128 notes. If a ringtone has a typo, it shows up in the menu as "#N is broken", and the alarm plays Classic Beep instead, so the alarm is never silent.

The volume stays the same the whole time the alarm rings. Change it with `C`, `3` (1 to 10, default 10). It is saved in flash. You can't change the volume while the alarm is ringing.

## Troubleshooting

- **LCD backlight is on but no text:** turn the small blue screw (contrast) on the back of the LCD with a screwdriver.
- **LCD shows nothing at all:** check SDA/SCL. The Arduino Serial Monitor (115200 baud) prints the LCD address it found.
- **Wrong keys come up:** the keypad cable might be reversed. Flip the 8 wires, or change the pin order in `config.h`. The Serial Monitor prints every key press.
- **No sound:** check the transistor is the S8050 and its legs are the right way round. The blue LED on the board should flicker while a melody plays. If it does, the problem is in the speaker circuit.
- **Faint ticking from the speaker each time the screen changes:** make sure the 10 µF capacitor is next to the LCD (see "LCD power capacitor") and not in the speaker circuit. Also check the speaker isn't warm, which means the wiring is wrong.
- **Stuck on "Connecting WiFi":** check `secrets.h`. The ESP32 only supports 2.4 GHz WiFi.

## Tests

The problem generator and the ringtone parser are plain C++ and have tests that run on a computer:

```
cd test
g++ -std=c++17 -I../MathAlarmClock test_math_problem.cpp ../MathAlarmClock/math_problem.cpp -o t && ./t
g++ -std=c++17 -I../MathAlarmClock test_ringtone.cpp ../MathAlarmClock/ringtone.cpp -o r && ./r
```

Run the ringtone test after adding your own melodies to check they're valid.
