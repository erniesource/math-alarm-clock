// Host-side tests for the problem generator.
// Build and run:  g++ -std=c++17 -I../MathAlarmClock test_math_problem.cpp ../MathAlarmClock/math_problem.cpp -o t && ./t
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>

#include "math_problem.h"

static std::mt19937 rng(12345);
static long rnd(long lo, long hi) {
  return std::uniform_int_distribution<long>(lo, hi)(rng);
}

static int failures = 0;
#define CHECK(cond, ...)                \
  do {                                  \
    if (!(cond)) {                      \
      failures++;                       \
      if (failures <= 30) {             \
        printf("FAIL: " __VA_ARGS__);   \
        printf("\n");                   \
      }                                 \
    }                                   \
  } while (0)

static void expectValue(const char *expr, long expected, int d = HARD) {
  bool ok;
  long v = evaluateExpression(expr, ok, d);
  CHECK(ok && v == expected, "%s -> %ld (ok=%d), expected %ld", expr, v, ok, expected);
}

static void expectInvalid(const char *expr, int d = HARD) {
  bool ok;
  evaluateExpression(expr, ok, d);
  CHECK(!ok, "%s should be invalid at %s", expr, difficultyName(d));
}

static int count(const char *s, char c) {
  int n = 0;
  for (; *s; s++) n += *s == c;
  return n;
}

int main() {
  // Order of operations and brackets.
  expectValue("2+3*4", 14);
  expectValue("(2+3)*4", 20);
  expectValue("20-6/3", 18);
  expectValue("(12+8)*7-30", 110);
  expectValue("10-4-3", 3);  // left to right
  expectValue("10-(4-3)", 9);
  expectValue("24/4/2", 3);
  expectValue("(4+5)*(9-6)", 27);
  expectValue("2*(9-(3+4))+5", 9);  // nested

  // Rules at Hard.
  expectInvalid("7/2");    // not exact
  expectInvalid("3-5");    // negative
  expectInvalid("13*14");  // both factors > 12
  expectInvalid("12*13");  // product > 150
  expectInvalid("8/0");
  expectInvalid("(1+2");
  expectInvalid("1+");

  // Limits grow with difficulty.
  expectInvalid("11*11", EASY);  // product > 100
  expectValue("23*37", 851, BRAIN_MELT);
  expectInvalid("26*30", BRAIN_MELT);  // both factors > 25

  // Generated problems.
  const int N = 20000;
  for (int d = 0; d < DIFFICULTY_COUNT; d++) {
    printf("%s:\n", difficultyName(d));
    int fallbacks = 0;
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < N; i++) {
      MathProblem p;
      generateProblem(p, d, rnd);
      bool ok;
      long v = evaluateExpression(p.text, ok, d);
      int ops = count(p.text, '+') + count(p.text, '-') + count(p.text, '*') + count(p.text, '/');
      bool hasBrackets = strchr(p.text, '(') != nullptr;

      CHECK(ok && v == p.answer, "%s answer mismatch", p.text);
      CHECK(p.answer >= 1 && p.answer <= 9999, "%s answer %d out of range", p.text, p.answer);
      CHECK((int)strlen(p.text) <= MAX_PROBLEM_LENGTH, "%s too long for the LCD", p.text);
      if (d == EASY) CHECK(ops == 1 && !hasBrackets, "%s not an Easy problem", p.text);
      if (d == MEDIUM) CHECK(ops == 2, "%s not a Medium problem", p.text);
      if (d >= HARD) CHECK(hasBrackets, "%s has no brackets", p.text);
      if (d == HARD) CHECK(ops == 3, "%s not a Hard problem", p.text);
      if (d >= VERY_HARD) CHECK(strchr(p.text, '*') && strchr(p.text, '/'), "%s needs * and /", p.text);
      if (d == VERY_HARD) CHECK(ops == 4 && p.answer <= 999, "%s not a Very Hard problem", p.text);
      if (d == BRAIN_MELT) CHECK(p.answer >= 100, "%s answer too small for Brain Melt", p.text);
      if (i < 6) printf("  %-17s = %d\n", p.text, p.answer);
      static char last[24];
      if (i > 0 && strcmp(p.text, last) == 0) fallbacks++;
      strcpy(last, p.text);
    }
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
    CHECK(fallbacks < N / 100, "%s repeats the same problem too often (%d)", difficultyName(d), fallbacks);
    printf("  %.3f ms per problem on this PC\n", ms / N);
  }

  if (failures) {
    printf("%d FAILURES\n", failures);
    return 1;
  }
  printf("All tests passed\n");
  return 0;
}
