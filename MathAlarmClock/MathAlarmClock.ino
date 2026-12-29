// Math Alarm Clock for the Freenove ESP32-S3 kit.
// The alarm only stops when you solve a math problem on the keypad.
//
// Keys on the clock screen:
//   A = set alarm   B = alarm on/off   C = settings   D = test alarm
// Settings:               1 = ringtone, 2 = set clock manually, 3 = volume, 4 = difficulty, D = back
// Difficulty:             A = next, B = previous, C = show an example, # = save, D = cancel
// Volume:                 A = louder, B = quieter, C = play/stop, # = save, D = cancel
// Choosing a ringtone:    A = next, B = previous, C = play/stop, # = save, D = cancel
// While entering a time:  digits = HHMM, A = AM/PM, * = backspace, # = save, D = cancel
// While ringing:          digits = answer, * = backspace, # = submit

#include <Arduino.h>
#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <WiFi.h>
#include <math.h>
#include <Wire.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "math_problem.h"
#include "ringtone.h"
#include "ringtones.h"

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

enum class Mode {
  Clock,
  Settings,
  PickRingtone,
  PickVolume,
  PickDifficulty,
  SetAlarm,
  SetClock,
  Ringing,
  WrongAnswer,
  Correct
};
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

// Difficulty
int difficulty = DEFAULT_DIFFICULTY;  // saved choice
int pickDifficulty = DEFAULT_DIFFICULTY;
bool showExample = false;
MathProblem example;

// Ringing
MathProblem problem;
char answer[5];
int answerLen = 0;
unsigned long messageUntilMs = 0;

// Ringtones
int ringtoneIndex = 0;  // saved choice
int pickIndex = 0;      // choice on the ringtone screen
int volume = DEFAULT_VOLUME;      // saved volume, 1-10
int pickVolume = DEFAULT_VOLUME;  // volume on the volume screen
char ringtoneNames[RINGTONE_COUNT][MAX_RINGTONE_NAME + 1];
Ringtone melody;        // the melody currently loaded for playback
bool melodyPlaying = false;
bool melodyRepeatPause = false;
int noteIndex = 0;
unsigned long noteStartMs = 0;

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

void saveAlarm() {
  prefs.putUChar("hour", alarmHour);
  prefs.putUChar("minute", alarmMinute);
  prefs.putBool("enabled", alarmEnabled);
}

// ---------------------------------------------------------------------------
// Speaker and melody player
// ---------------------------------------------------------------------------

const uint8_t SPEAKER_RESOLUTION_BITS = 10;
uint32_t speakerDuty = 512;
uint16_t currentFreq = 1;  // 1 forces the next speakerTone() call to write

// A square wave is loudest at 50% duty (512 of 1024). Its loudness follows
// sin(pi * duty), so this picks the duty that gives about 3 dB per step.
void setVolume(int level) {
  level = constrain(level, 1, 10);
  double amplitude = pow(10.0, -(10 - level) * 3.0 / 20.0);
  speakerDuty = (uint32_t)lround(1024.0 * asin(amplitude) / M_PI);
  currentFreq = 1;  // apply to the note that is playing now
}

void speakerTone(uint16_t freq) {
  if (freq == currentFreq) return;
  currentFreq = freq;
  if (freq == 0) {
    ledcWrite(SPEAKER_PIN, 0);
  } else {
    ledcChangeFrequency(SPEAKER_PIN, freq, SPEAKER_RESOLUTION_BITS);
    ledcWrite(SPEAKER_PIN, speakerDuty);
  }
}

// Loads a ringtone. Falls back to the first one if the text is broken, so
// the alarm can never be silent.
void startMelody(int index) {
  if (index < 0 || index >= RINGTONE_COUNT || !parseRtttl(RINGTONES[index], melody)) {
    Serial.printf("Ringtone %d is broken, using %s\n", index, ringtoneNames[0]);
    parseRtttl(RINGTONES[0], melody);
  }
  noteIndex = 0;
  noteStartMs = millis();
  melodyRepeatPause = false;
  melodyPlaying = true;
}

void stopMelody() {
  melodyPlaying = false;
  speakerTone(0);
}

// Called every loop. Plays each note for 90% of its length with a short gap
// so repeated notes are distinct, then repeats the melody after a pause.
void updateMelody() {
  if (!melodyPlaying || melody.count == 0) {
    speakerTone(0);
    return;
  }
  unsigned long now = millis();
  if (melodyRepeatPause) {
    if (now - noteStartMs < RINGTONE_REPEAT_PAUSE_MS) {
      speakerTone(0);
      return;
    }
    melodyRepeatPause = false;
    noteIndex = 0;
    noteStartMs = now;
  }
  if (now - noteStartMs >= melody.notes[noteIndex].ms) {
    noteIndex++;
    noteStartMs = now;
    if (noteIndex >= melody.count) {
      melodyRepeatPause = true;
      speakerTone(0);
      return;
    }
  }
  const Note &note = melody.notes[noteIndex];
  speakerTone(now - noteStartMs < note.ms * 9UL / 10 ? note.freq : 0);
}

// ---------------------------------------------------------------------------
// Alarm
// ---------------------------------------------------------------------------

void newProblem() {
  generateProblem(problem, difficulty, hardwareRandom);
  answerLen = 0;
  answer[0] = '\0';
  Serial.printf("Problem: %s = %d\n", problem.text, problem.answer);
}

void startRinging() {
  if (mode == Mode::Ringing || mode == Mode::WrongAnswer) return;
  mode = Mode::Ringing;
  startMelody(ringtoneIndex);  // replaces any ringtone preview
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
      stopMelody();
    } else {
      mode = Mode::WrongAnswer;  // melody keeps playing
    }
    messageUntilMs = millis() + (mode == Mode::Correct ? CORRECT_MESSAGE_MS : WRONG_MESSAGE_MS);
  }
  // A, B, C, D do nothing while ringing: no way out except the right answer.
}

void handleRingtoneKey(char key) {
  if (key == 'A' || key == 'B') {
    pickIndex = (pickIndex + (key == 'A' ? 1 : RINGTONE_COUNT - 1)) % RINGTONE_COUNT;
    if (melodyPlaying) startMelody(pickIndex);  // keep previewing the new one
  } else if (key == 'C') {
    if (melodyPlaying) stopMelody();
    else startMelody(pickIndex);
  } else if (key == '#') {
    ringtoneIndex = pickIndex;
    prefs.putUChar("ringtone", ringtoneIndex);
    Serial.printf("Ringtone set to %s\n", ringtoneNames[ringtoneIndex]);
    stopMelody();
    mode = Mode::Clock;
  } else if (key == 'D') {
    stopMelody();
    mode = Mode::Clock;
  }
}

void handleVolumeKey(char key) {
  if (key == 'A' || key == 'B') {
    pickVolume = constrain(pickVolume + (key == 'A' ? 1 : -1), 1, 10);
    setVolume(pickVolume);
  } else if (key == 'C') {
    if (melodyPlaying) stopMelody();
    else startMelody(ringtoneIndex);
  } else if (key == '#' || key == 'D') {
    if (key == '#') {
      volume = pickVolume;
      prefs.putUChar("volume", volume);
      Serial.printf("Volume set to %d\n", volume);
    }
    setVolume(volume);  // D puts the old volume back
    stopMelody();
    mode = Mode::Clock;
  }
}

void handleDifficultyKey(char key) {
  if (key == 'A' || key == 'B') {
    pickDifficulty = (pickDifficulty + (key == 'A' ? 1 : DIFFICULTY_COUNT - 1)) % DIFFICULTY_COUNT;
    showExample = false;
  } else if (key == 'C') {
    generateProblem(example, pickDifficulty, hardwareRandom);  // new one each press
    showExample = true;
    Serial.printf("Example: %s = %d\n", example.text, example.answer);
  } else if (key == '#') {
    difficulty = pickDifficulty;
    prefs.putUChar("difficulty", difficulty);
    Serial.printf("Difficulty set to %s\n", difficultyName(difficulty));
    mode = Mode::Clock;
  } else if (key == 'D') {
    mode = Mode::Clock;
  }
}

void handleKey(char key) {
  Serial.printf("Key: %c\n", key);
  switch (mode) {
    case Mode::Clock:
      if (key == 'A') beginEntry(Mode::SetAlarm);
      else if (key == 'B') {
        alarmEnabled = !alarmEnabled;
        saveAlarm();
      } else if (key == 'C') mode = Mode::Settings;
      else if (key == 'D') startRinging();
      break;
    case Mode::Settings:
      if (key == '1') {
        pickIndex = ringtoneIndex;
        mode = Mode::PickRingtone;
      } else if (key == '2') beginEntry(Mode::SetClock);
      else if (key == '3') {
        pickVolume = volume;
        mode = Mode::PickVolume;
      } else if (key == '4') {
        pickDifficulty = difficulty;
        showExample = false;
        mode = Mode::PickDifficulty;
      }
      else if (key == 'D') mode = Mode::Clock;
      break;
    case Mode::PickRingtone:
      handleRingtoneKey(key);
      break;
    case Mode::PickVolume:
      handleVolumeKey(key);
      break;
    case Mode::PickDifficulty:
      handleDifficultyKey(key);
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

void problemForLcd(char *out, const MathProblem &problem = ::problem) {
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
        showLine(0, "C,2 = set clock");
      }
      if (alarmEnabled) {
        snprintf(line, sizeof(line), "Alarm %2d:%02d %s", to12h(alarmHour),
                 alarmMinute, alarmHour >= 12 ? "PM" : "AM");
        showLine(1, line);
      } else {
        showLine(1, "Alarm off");
      }
      break;

    case Mode::Settings:
      showLine(0, "1 Ringtone 3 Vol");
      showLine(1, "2 Clock 4 Level");
      break;

    case Mode::PickRingtone:
      showLine(0, ringtoneNames[pickIndex]);
      snprintf(line, sizeof(line), "%d/%d A/B C:%s", pickIndex + 1, RINGTONE_COUNT,
               melodyPlaying ? "stop" : "play");
      showLine(1, line);
      break;

    case Mode::PickVolume:
      snprintf(line, sizeof(line), "Volume: %d/10", pickVolume);
      showLine(0, line);
      showLine(1, melodyPlaying ? "A+ B- C:stop #OK" : "A+ B- C:play #OK");
      break;

    case Mode::PickDifficulty:
      if (showExample) {
        problemForLcd(line, example);
        showLine(0, line);
      } else {
        showLine(0, difficultyName(pickDifficulty));
      }
      snprintf(line, sizeof(line), "%d/%d A/B C:ex #OK", pickDifficulty + 1, DIFFICULTY_COUNT);
      showLine(1, line);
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

  ledcAttach(SPEAKER_PIN, 2000, SPEAKER_RESOLUTION_BITS);
  speakerTone(0);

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
  volume = constrain(prefs.getUChar("volume", DEFAULT_VOLUME), 1, 10);
  setVolume(volume);
  difficulty = prefs.getUChar("difficulty", DEFAULT_DIFFICULTY);
  if (difficulty >= DIFFICULTY_COUNT) difficulty = DEFAULT_DIFFICULTY;
  ringtoneIndex = prefs.getUChar("ringtone", 0);
  if (ringtoneIndex >= RINGTONE_COUNT) ringtoneIndex = 0;  // list got shorter

  // Ringtone names for the menu (parsing also checks each one is valid).
  for (int i = 0; i < RINGTONE_COUNT; i++) {
    if (parseRtttl(RINGTONES[i], melody)) {
      strcpy(ringtoneNames[i], melody.name);
    } else {
      snprintf(ringtoneNames[i], sizeof(ringtoneNames[i]), "#%d is broken", i + 1);
      Serial.printf("Ringtone %d could not be read: %s\n", i + 1, RINGTONES[i]);
    }
  }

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
  updateMelody();
  draw();
  delay(2);
}
