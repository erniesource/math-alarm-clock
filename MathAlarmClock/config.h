// Hardware and behavior settings. Change pins here if you wire differently.
#pragma once

// ---------- LCD1602 with I2C backpack ----------
// These pins are free when the camera is attached.
#define LCD_SDA_PIN 14
#define LCD_SCL_PIN 21
// The sketch tries both common addresses (0x27 and 0x3F) automatically.

// ---------- 4x4 keypad ----------
// Keypad connector pins 1-4 are rows, 5-8 are columns (left to right,
// keys facing you).
#define KEYPAD_ROW_PINS {42, 41, 40, 39}
#define KEYPAD_COL_PINS {38, 1, 47, 3}

// ---------- Buzzer ----------
#define BUZZER_PIN 2
// 0 = active buzzer (sealed black bottom, beeps on its own with power)
// 1 = passive buzzer (green circuit board visible on the bottom)
#define BUZZER_PASSIVE 0
#define PASSIVE_BUZZER_FREQ_HZ 2700

// ---------- Time ----------
// US Eastern time with automatic daylight saving (EST/EDT).
#define TIMEZONE "EST5EDT,M3.2.0,M11.1.0"
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.nist.gov"

// ---------- Alarm behavior ----------
// How long "Wrong! Ans: ..." stays on screen before the next problem.
#define WRONG_MESSAGE_MS 3000
#define CORRECT_MESSAGE_MS 3000
