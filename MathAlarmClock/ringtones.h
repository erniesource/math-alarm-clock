// Built-in alarm melodies, in RTTTL format (see ringtone.h).
//
// To add your own: search the web for "<song name> RTTTL", paste the text as a
// new line in the list below, and upload again. The part before the first ':'
// is the name shown on the LCD (up to 16 characters).
// Each song can have up to 128 notes.
#pragma once

const char *const RINGTONES[] = {
    "Classic Beep:d=16,o=7,b=125:c,p,c,p,c,p,c,4p",
    "Rising:d=16,o=5,b=180:c,e,g,c6,e6,g6,c7,4p,c7,g6,e6,c6,g,e,c,4p",
    "Ode to Joy:d=4,o=5,b=140:e,e,f,g,g,f,e,d,c,c,d,e,e.,8d,2d,e,e,f,g,g,f,e,d,c,c,d,e,d.,8c,2c",
    "Fur Elise:d=8,o=5,b=125:32p,e6,d#6,e6,d#6,e6,b,d6,c6,4a.,32p,c,e,a,4b.,32p,e,g#,b,4c.6,32p,e,e6,d#6,e6,d#6,e6,b,d6,c6,4a.,32p,c,e,a,4b.,32p,d,c6,b,2a",
    "Mountain King:d=8,o=5,b=160:a4,b4,c,d,e,c,4e,d#,b4,4d#,d,a#4,4d,a4,b4,c,d,e,c,e,a,g,e,c,e,2g",
    "Entertainer:d=4,o=5,b=140:8d,8d#,8e,c6,8e,c6,8e,2c.6,8c6,8d6,8d#6,8e6,8c6,8d6,e6,8b,d6,2c6",
};

const int RINGTONE_COUNT = sizeof(RINGTONES) / sizeof(RINGTONES[0]);
