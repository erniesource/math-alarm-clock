// Math Alarm Clock for the Freenove ESP32-S3 kit.
// The alarm only stops when you solve a math problem on the keypad.
//
// Keys on the clock screen:
//   A = set alarm   B = alarm on/off   C = set clock manually   D = test alarm
// While entering a time:  digits = HHMM, A = AM/PM, * = backspace, # = save, D = cancel
// While ringing:          digits = answer, * = backspace, # = submit

#include <Arduino.h>
#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "math_problem.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------

char keyMap[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'},
};
byte rowPins[4] = KEYPAD_ROW_PINS;
byte colPins[4] = KEYPAD_COL_PINS;
Keypad keypad = Keypad(makeKeymap(keyMap), rowPins, colPins, 4, 4);

LiquidCrystal_I2C *lcd = nullptr;
Preferences prefs;

// Custom LCD characters for x and ÷ (slot 0 is avoided because it is '\0').
const char TIMES_CHAR = '\x01';
const char DIVIDE_CHAR = '\x02';
uint8_t timesGlyph[8] = {0b00000, 0b10001, 0b01010, 0b00100,
                         0b01010, 0b10001, 0b00000, 0b00000};
uint8_t divideGlyph[8] = {0b00000, 0b00100, 0b00000, 0b11111,
                          0b00000, 0b00100, 0b00000, 0b00000};

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

enum class Mode { Clock, SetAlarm, SetClock, Ringing, WrongAnswer, Correct };
Mode mode = Mode::Clock;

int alarmHour = 7;  // 0-23
int alarmMinute = 0;
bool alarmEnabled = false;
long lastTriggerKey = -1;  // stops the alarm re-ringing in the same minute

// Time entry (HHMM, 12-hour)
char entry[5];
int entryLen = 0;
bool entryPm = false;
unsigned long invalidUntilMs = 0;

// Ringing
MathProblem problem;
char answer[5];
int answerLen = 0;
unsigned long ringStartMs = 0;
unsigned long messageUntilMs = 0;

const bool wifiConfigured = strlen(WIFI_SSID) > 0;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

long hardwareRandom(long lo, long hi) {
  return lo + (long)(esp_random() % (uint32_t)(hi - lo + 1));
}

bool getNow(struct tm &t) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;  // clock not set yet
  localtime_r(&now, &t);
  return true;
}

int to12h(int hour24) {
  int h = hour24 % 12;
  return h == 0 ? 12 : h;
}

int to24h(int hour12, bool pm) {
  if (hour12 == 12) return pm ? 12 : 0;
  return hour12 + (pm ? 12 : 0);
}

// Writes a 16-character line, only touching the LCD when it changed.
void showLine(int row, const char *text) {
  static char shown[2][17] = {"", ""};
  char padded[17];
  snprintf(padded, sizeof(padded), "%-16s", text);
  if (strcmp(padded, shown[row]) == 0) return;
  strcpy(shown[row], padded);
  lcd->setCursor(0, row);
  lcd->print(padded);
}

void setBuzzer(bool on) {
  static bool isOn = false;
  if (on == isOn) return;
  isOn = on;
#if BUZZER_PASSIVE
  if (on) tone(BUZZER_PIN, PASSIVE_BUZZER_FREQ_HZ);
  else noTone(BUZZER_PIN);
#else
  digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
#endif
}

void saveAlarm() {
  prefs.putUChar("hour", alarmHour);
  prefs.putUChar("minute", alarmMinute);
  prefs.putBool("enabled", alarmEnabled);
}

// ---------------------------------------------------------------------------
// Alarm
// ---------------------------------------------------------------------------

void newProblem() {
  generateHardProblem(problem, hardwareRandom);
  answerLen = 0;
  answer[0] = '\0';
  Serial.printf("Problem: %s = %d\n", problem.text, problem.answer);
}

void startRinging() {
  if (mode == Mode::Ringing || mode == Mode::WrongAnswer) return;
  ringStartMs = millis();
  mode = Mode::Ringing;
  newProblem();
}

void checkAlarm() {
  struct tm t;
  if (!alarmEnabled || !getNow(t)) return;
  if (t.tm_hour != alarmHour || t.tm_min != alarmMinute) return;
  long key = ((long)t.tm_year * 400 + t.tm_yday) * 1440 + t.tm_hour * 60 + t.tm_min;
  if (key == lastTriggerKey) return;
  lastTriggerKey = key;
  startRinging();
}

// Beeps get faster the longer the alarm rings.
void updateBuzzer() {
  if (mode != Mode::Ringing && mode != Mode::WrongAnswer) {
    setBuzzer(false);
    return;
  }
  unsigned long elapsed = millis() - ringStartMs;
  unsigned long period, onTime;
  if (elapsed < 60000UL) {
    period = 1000; onTime = 200;
  } else if (elapsed < 180000UL) {
    period = 500; onTime = 200;
  } else {
    period = 200; onTime = 100;
  }
  setBuzzer(elapsed % period < onTime);
}

// ---------------------------------------------------------------------------
// Keypad handling
// ---------------------------------------------------------------------------

void beginEntry(Mode entryMode) {
  mode = entryMode;
  entryLen = 0;
  entry[0] = '\0';
  struct tm t;
  if (entryMode == Mode::SetAlarm) entryPm = alarmHour >= 12;
  else entryPm = getNow(t) ? t.tm_hour >= 12 : false;
}

void finishEntry() {
  if (entryLen != 4) {
    invalidUntilMs = millis() + 1500;
    return;
  }
  int h12 = (entry[0] - '0') * 10 + (entry[1] - '0');
  int minute = (entry[2] - '0') * 10 + (entry[3] - '0');
  if (h12 < 1 || h12 > 12 || minute > 59) {
    invalidUntilMs = millis() + 1500;
    entryLen = 0;
    entry[0] = '\0';
    return;
  }
  int h24 = to24h(h12, entryPm);

  if (mode == Mode::SetAlarm) {
    alarmHour = h24;
    alarmMinute = minute;
    alarmEnabled = true;
    saveAlarm();
    Serial.printf("Alarm set to %02d:%02d\n", alarmHour, alarmMinute);
  } else {
    struct tm t;
    if (!getNow(t)) {  // date unknown: use Jan 1 2025
      memset(&t, 0, sizeof(t));
      t.tm_year = 125;
      t.tm_mday = 1;
    }
    t.tm_hour = h24;
    t.tm_min = minute;
    t.tm_sec = 0;
    t.tm_isdst = -1;
    struct timeval tv = {mktime(&t), 0};
    settimeofday(&tv, nullptr);
    Serial.printf("Clock set to %02d:%02d\n", h24, minute);
  }
  mode = Mode::Clock;
}

void handleEntryKey(char key) {
  if (key >= '0' && key <= '9') {
    if (entryLen < 4) {
      entry[entryLen++] = key;
      entry[entryLen] = '\0';
    }
  } else if (key == '*') {
    if (entryLen > 0) entry[--entryLen] = '\0';
  } else if (key == 'A') {
    entryPm = !entryPm;
  } else if (key == '#') {
    finishEntry();
  } else if (key == 'D') {
    mode = Mode::Clock;
  }
}

void handleRingingKey(char key) {
  if (key >= '0' && key <= '9') {
    if (answerLen < 4) {
      answer[answerLen++] = key;
      answer[answerLen] = '\0';
    }
  } else if (key == '*') {
    if (answerLen > 0) answer[--answerLen] = '\0';
  } else if (key == '#' && answerLen > 0) {
    if (atoi(answer) == problem.answer) {
      mode = Mode::Correct;
      setBuzzer(false);
    } else {
      mode = Mode::WrongAnswer;  // buzzer keeps going
    }
    messageUntilMs = millis() + (mode == Mode::Correct ? CORRECT_MESSAGE_MS : WRONG_MESSAGE_MS);
  }
  // A, B, C, D do nothing while ringing: no way out except the right answer.
}

void handleKey(char key) {
  Serial.printf("Key: %c\n", key);
  switch (mode) {
    case Mode::Clock:
      if (key == 'A') beginEntry(Mode::SetAlarm);
      else if (key == 'B') {
        alarmEnabled = !alarmEnabled;
        saveAlarm();
      } else if (key == 'C') beginEntry(Mode::SetClock);
      else if (key == 'D') startRinging();
      break;
    case Mode::SetAlarm:
    case Mode::SetClock:
      handleEntryKey(key);
      break;
    case Mode::Ringing:
      handleRingingKey(key);
      break;
    case Mode::WrongAnswer:
    case Mode::Correct:
      break;  // ignore keys while the message is showing
  }
}

void updateTimers() {
  if (mode == Mode::WrongAnswer && millis() > messageUntilMs) {
    mode = Mode::Ringing;
    newProblem();
  } else if (mode == Mode::Correct && millis() > messageUntilMs) {
    mode = Mode::Clock;
  }
}

// ---------------------------------------------------------------------------
// Display
// ---------------------------------------------------------------------------

void problemForLcd(char *out) {
  for (const char *p = problem.text; *p; p++) {
    *out++ = *p == '*' ? TIMES_CHAR : (*p == '/' ? DIVIDE_CHAR : *p);
  }
  *out = '\0';
}

void draw() {
  char line[32];
  struct tm t;

  switch (mode) {
    case Mode::Clock:
      if (getNow(t)) {
        snprintf(line, sizeof(line), "  %2d:%02d:%02d %s", to12h(t.tm_hour),
                 t.tm_min, t.tm_sec, t.tm_hour >= 12 ? "PM" : "AM");
        showLine(0, line);
      } else if (wifiConfigured && WiFi.status() != WL_CONNECTED) {
        showLine(0, "Connecting WiFi");
      } else if (wifiConfigured) {
        showLine(0, "Getting time...");
      } else {
        showLine(0, "C = set clock");
      }
      if (alarmEnabled) {
        snprintf(line, sizeof(line), "Alarm %2d:%02d %s", to12h(alarmHour),
                 alarmMinute, alarmHour >= 12 ? "PM" : "AM");
        showLine(1, line);
      } else {
        showLine(1, "Alarm off");
      }
      break;

    case Mode::SetAlarm:
    case Mode::SetClock: {
      if (millis() < invalidUntilMs) {
        showLine(0, "Invalid time!");
      } else {
        showLine(0, mode == Mode::SetAlarm ? "Alarm  A=AM/PM" : "Clock  A=AM/PM");
      }
      char d[4];
      for (int i = 0; i < 4; i++) d[i] = i < entryLen ? entry[i] : '_';
      snprintf(line, sizeof(line), "%c%c:%c%c %s  #=OK", d[0], d[1], d[2], d[3],
               entryPm ? "PM" : "AM");
      showLine(1, line);
      break;
    }

    case Mode::Ringing: {
      problemForLcd(line);
      showLine(0, line);
      char typed[16];
      snprintf(typed, sizeof(typed), "= %s_", answer);
      snprintf(line, sizeof(line), "%-12s#=OK", typed);
      showLine(1, line);
      break;
    }

    case Mode::WrongAnswer:
      problemForLcd(line);
      showLine(0, line);
      snprintf(line, sizeof(line), "Wrong! Ans: %d", problem.answer);
      showLine(1, line);
      break;

    case Mode::Correct:
      showLine(0, "Correct!");
      showLine(1, "Good morning :)");
      break;
  }
}

// ---------------------------------------------------------------------------
// Setup and loop
// ---------------------------------------------------------------------------

uint8_t findLcdAddress() {
  const uint8_t candidates[] = {0x27, 0x3F};
  for (uint8_t addr : candidates) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) return addr;
  }
  Serial.println("LCD not found on I2C, check SDA/SCL wiring. Trying 0x27.");
  return 0x27;
}

void setup() {
  Serial.begin(115200);

#if !BUZZER_PASSIVE
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
#endif

  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN);
  uint8_t addr = findLcdAddress();
  Serial.printf("LCD at 0x%02X\n", addr);
  lcd = new LiquidCrystal_I2C(addr, 16, 2);
  lcd->init();
  lcd->backlight();
  lcd->createChar(1, timesGlyph);
  lcd->createChar(2, divideGlyph);
  lcd->clear();

  prefs.begin("alarm", false);
  alarmHour = prefs.getUChar("hour", 7);
  alarmMinute = prefs.getUChar("minute", 0);
  alarmEnabled = prefs.getBool("enabled", false);

  if (wifiConfigured) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);  // keeps re-syncing
  } else {
    setenv("TZ", TIMEZONE, 1);
    tzset();
  }
}

void loop() {
  char key = keypad.getKey();
  if (key) handleKey(key);
  checkAlarm();
  updateTimers();
  updateBuzzer();
  draw();
  delay(2);
}
