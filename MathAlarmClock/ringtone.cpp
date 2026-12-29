#include "ringtone.h"

#include <math.h>
#include <string.h>

namespace {

void skipSpaces(const char *&p) {
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
}

bool readNumber(const char *&p, int &value) {
  if (*p < '0' || *p > '9') return false;
  value = 0;
  while (*p >= '0' && *p <= '9') {
    value = value * 10 + (*p++ - '0');
    if (value > 10000) return false;
  }
  return true;
}

bool validLength(int d) {
  return d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32;
}

// Semitone of a note letter within an octave, C = 0.
int semitone(char letter) {
  switch (letter) {
    case 'c': return 0;
    case 'd': return 2;
    case 'e': return 4;
    case 'f': return 5;
    case 'g': return 7;
    case 'a': return 9;
    case 'b': return 11;
    default: return -1;
  }
}

uint16_t frequency(int semi, int octave) {
  int n = octave * 12 + semi;  // A4 (440 Hz) is n = 57
  return (uint16_t)lround(440.0 * pow(2.0, (n - 57) / 12.0));
}

bool fail(Ringtone &out) {
  out.count = 0;
  return false;
}

}  // namespace

bool parseRtttl(const char *text, Ringtone &out) {
  out.count = 0;
  out.name[0] = '\0';
  if (!text) return false;

  // 1. Name
  const char *p = text;
  const char *colon = strchr(p, ':');
  if (!colon) return fail(out);
  int nameLen = (int)(colon - p);
  if (nameLen > MAX_RINGTONE_NAME) nameLen = MAX_RINGTONE_NAME;
  memcpy(out.name, p, nameLen);
  out.name[nameLen] = '\0';
  p = colon + 1;

  // 2. Defaults
  int defLength = 4, defOctave = 6, bpm = 63;
  skipSpaces(p);
  while (*p && *p != ':') {
    char key = (char)(*p | 0x20);  // lower case
    p++;
    skipSpaces(p);
    if (*p != '=') return fail(out);
    p++;
    skipSpaces(p);
    int value;
    if (!readNumber(p, value)) return fail(out);
    if (key == 'd') defLength = value;
    else if (key == 'o') defOctave = value;
    else if (key == 'b') bpm = value;
    else return fail(out);
    skipSpaces(p);
    if (*p == ',') p++;
    skipSpaces(p);
  }
  if (*p != ':') return fail(out);
  p++;
  if (!validLength(defLength) || defOctave < 3 || defOctave > 8 || bpm < 20 || bpm > 900)
    return fail(out);

  const double wholeNoteMs = 60000.0 * 4 / bpm;

  // 3. Notes
  while (true) {
    skipSpaces(p);
    if (*p == '\0') break;

    int length = defLength;
    if (*p >= '0' && *p <= '9') {
      if (!readNumber(p, length) || !validLength(length)) return fail(out);
    }

    char letter = (char)(*p | 0x20);
    bool isPause = letter == 'p';
    int semi = semitone(letter);
    if (!isPause && semi < 0) return fail(out);
    p++;

    if (*p == '#' || *p == '_') {
      semi++;
      p++;
    }
    bool dotted = false;
    if (*p == '.') {
      dotted = true;
      p++;
    }
    int octave = defOctave;
    if (*p >= '0' && *p <= '9') octave = *p++ - '0';
    if (*p == '.') {
      dotted = true;
      p++;
    }
    if (octave < 3 || octave > 8) return fail(out);

    double ms = wholeNoteMs / length;
    if (dotted) ms *= 1.5;
    if (out.count >= MAX_NOTES) return fail(out);
    out.notes[out.count].freq = isPause ? 0 : frequency(semi, octave);
    out.notes[out.count].ms = (uint16_t)lround(ms);
    out.count++;

    skipSpaces(p);
    if (*p == ',') {
      p++;
    } else if (*p != '\0') {
      return fail(out);
    }
  }

  if (out.count == 0) return false;
  return true;
}
