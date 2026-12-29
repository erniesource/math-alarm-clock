// Host-side tests for the RTTTL parser and the built-in ringtones.
// Build and run:  g++ -std=c++17 -I../MathAlarmClock test_ringtone.cpp ../MathAlarmClock/ringtone.cpp -o r && ./r
#include <cstdio>
#include <cstring>

#include "ringtone.h"
#include "ringtones.h"

static int failures = 0;
#define CHECK(cond, ...)            \
  do {                              \
    if (!(cond)) {                  \
      failures++;                   \
      printf("FAIL: " __VA_ARGS__); \
      printf("\n");                 \
    }                               \
  } while (0)

int main() {
  static Ringtone r;

  // Pitch, length, dots, pauses and sharps.
  CHECK(parseRtttl("Test:d=4,o=4,b=120:a,8a5,a.,p,c#,2c.5,16g6", r), "basic parse");
  CHECK(strcmp(r.name, "Test") == 0, "name is '%s'", r.name);
  CHECK(r.count == 7, "count %d", r.count);
  CHECK(r.notes[0].freq == 440 && r.notes[0].ms == 500, "a4 quarter: %u Hz %u ms", r.notes[0].freq, r.notes[0].ms);
  CHECK(r.notes[1].freq == 880 && r.notes[1].ms == 250, "a5 eighth: %u Hz %u ms", r.notes[1].freq, r.notes[1].ms);
  CHECK(r.notes[2].ms == 750, "dotted quarter %u ms", r.notes[2].ms);
  CHECK(r.notes[3].freq == 0, "pause");
  CHECK(r.notes[4].freq == 277, "c#4 %u Hz", r.notes[4].freq);
  CHECK(r.notes[5].freq == 523 && r.notes[5].ms == 1500, "dotted half c5 (dot before octave): %u Hz %u ms", r.notes[5].freq, r.notes[5].ms);
  CHECK(r.notes[6].freq == 1568, "g6 %u Hz", r.notes[6].freq);

  // Spaces and upper case are accepted.
  CHECK(parseRtttl("Spaced : d=8, o=5, b=100 : C, D#, 4E", r) && r.count == 3, "spaces/upper case");

  // Malformed input is rejected.
  CHECK(!parseRtttl("no colons here", r), "missing sections");
  CHECK(!parseRtttl("X:d=4,o=5,b=120:h", r), "bad note letter");
  CHECK(!parseRtttl("X:d=3,o=5,b=120:c", r), "bad length");
  CHECK(!parseRtttl("X:d=4,o=5,b=120:", r), "no notes");
  CHECK(!parseRtttl("X:d=4,o=5,b=120:c,,d", r), "empty note");
  CHECK(!parseRtttl(nullptr, r), "null");

  // Every built-in ringtone parses and fits on the LCD.
  for (int i = 0; i < RINGTONE_COUNT; i++) {
    bool ok = parseRtttl(RINGTONES[i], r);
    long total = 0;
    for (int n = 0; n < r.count; n++) total += r.notes[n].ms;
    CHECK(ok, "built-in ringtone %d does not parse", i);
    CHECK(strlen(r.name) <= 16, "name '%s' too long for the LCD", r.name);
    printf("  %-14s %3d notes, %4.1f s\n", r.name, r.count, total / 1000.0);
  }

  if (failures) {
    printf("%d FAILURES\n", failures);
    return 1;
  }
  printf("All tests passed\n");
  return 0;
}
