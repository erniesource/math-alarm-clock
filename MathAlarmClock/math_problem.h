// Math problem generator for the alarm.
// Plain C++ (no Arduino dependencies) so it can be unit tested on a computer.
#pragma once

enum Difficulty {
  EASY,        // one operation, e.g. 47+38 or 9*7
  MEDIUM,      // two operations, e.g. 6*7+15
  HARD,        // 4 numbers, 3 operations, brackets, e.g. (17+8)*6-34
  VERY_HARD,   // 5 numbers, 4 operations, both * and /, sometimes nested brackets
  BRAIN_MELT,  // bigger numbers and products, answers up to 9999
  DIFFICULTY_COUNT
};

const int MAX_PROBLEM_LENGTH = 16;  // one LCD line

struct MathProblem {
  char text[24];  // e.g. "(17+8)*6-34". '*' = multiply, '/' = divide
  int answer;     // always a whole number, at most 9999
};

// Returns a random integer from lo to hi (both inclusive).
typedef long (*RandomFn)(long lo, long hi);

// Name shown on the LCD, e.g. "Very Hard".
const char *difficultyName(int difficulty);

// Builds a random problem for the difficulty. Every step stays a
// non-negative whole number, divisions always come out even, and any
// brackets change the answer.
void generateProblem(MathProblem &out, int difficulty, RandomFn rnd);

// Evaluates an expression using normal order of operations and brackets.
// Sets ok = false if the expression is malformed or breaks a rule of the
// difficulty (inexact division, negative intermediate result, too-large
// multiplication, ...).
long evaluateExpression(const char *expr, bool &ok, int difficulty = HARD);
