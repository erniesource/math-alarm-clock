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

// ---------- Speaker ----------
// Driven through an S8050 transistor (see README). GPIO 2 also has the
// board's blue LED on it, so the LED flickers while a melody plays.
#define SPEAKER_PIN 2
// Volume used until you change it in Settings (C, 3).
// 1 (quietest) to 10 (loudest). Each step is about 3 dB.
// The volume stays the same the whole time the alarm rings.
#define DEFAULT_VOLUME 10
// Silence between repeats of the melody while the alarm rings.
#define RINGTONE_REPEAT_PAUSE_MS 800

// ---------- Time ----------
// US Eastern time with automatic daylight saving (EST/EDT).
#define TIMEZONE "EST5EDT,M3.2.0,M11.1.0"
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.nist.gov"

// ---------- Alarm behavior ----------
// Used until you change it in Settings (C, 4).
// EASY, MEDIUM, HARD, VERY_HARD or BRAIN_MELT
#define DEFAULT_DIFFICULTY HARD
// How long "Wrong! Ans: ..." stays on screen before the next problem.
#define WRONG_MESSAGE_MS 3000
#define CORRECT_MESSAGE_MS 3000
