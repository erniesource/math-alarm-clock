// RTTTL ringtone parser (the old Nokia ringtone text format).
// Plain C++ (no Arduino dependencies) so it can be unit tested on a computer.
//
// Format:  name:d=4,o=5,b=120:8c6,8e6,4g6,p,...
//   d = default note length (1, 2, 4, 8, 16, 32), o = default octave, b = beats per minute
//   Each note: [length]letter[#][.][octave][.]   letter is a-g, or p for a pause
#pragma once

#include <stdint.h>

struct Note {
  uint16_t freq;  // Hz, 0 = pause
  uint16_t ms;    // how long the note lasts
};

const int MAX_NOTES = 128;
const int MAX_RINGTONE_NAME = 16;

struct Ringtone {
  char name[MAX_RINGTONE_NAME + 1];
  Note notes[MAX_NOTES];
  int count;  // 0 if the text could not be parsed
};

// Parses an RTTTL string. Returns false (and count = 0) if it is malformed.
bool parseRtttl(const char *text, Ringtone &out);
