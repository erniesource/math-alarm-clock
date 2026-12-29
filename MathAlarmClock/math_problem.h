// Math problem generator for the alarm.
// Plain C++ (no Arduino dependencies) so it can be unit tested on a computer.
#pragma once

struct MathProblem {
  char text[24];  // e.g. "(17+8)*6-34". '*' = multiply, '/' = divide
  int answer;     // always a whole number from 1 to 999
};

// Returns a random integer from lo to hi (both inclusive).
typedef long (*RandomFn)(long lo, long hi);

// Builds a "hard" problem: 4 numbers, 3 operations, at least one pair of
// brackets that actually changes the result, at least one of * or /, and at
// least one of + or -. Every step stays a non-negative whole number and the
// numbers are kept small enough to solve in under 30 seconds.
void generateHardProblem(MathProblem &out, RandomFn rnd);

// Evaluates an expression using normal order of operations and brackets.
// Sets ok = false if the expression is malformed or breaks a difficulty rule
// (inexact division, negative intermediate result, too-large multiplication).
long evaluateExpression(const char *expr, bool &ok);
