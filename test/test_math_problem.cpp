// Host-side tests for the problem generator.
// Build and run:  g++ -std=c++17 -I../MathAlarmClock test_math_problem.cpp ../MathAlarmClock/math_problem.cpp -o t && ./t
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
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
      printf("FAIL: " __VA_ARGS__);     \
      printf("\n");                     \
    }                                   \
  } while (0)

static void expectValue(const char *expr, long expected) {
  bool ok;
  long v = evaluateExpression(expr, ok);
  CHECK(ok && v == expected, "%s -> %ld (ok=%d), expected %ld", expr, v, ok, expected);
}

static void expectInvalid(const char *expr) {
  bool ok;
  evaluateExpression(expr, ok);
  CHECK(!ok, "%s should be invalid", expr);
}

int main() {
  // Order of operations and brackets.
  expectValue("2+3*4", 14);
  expectValue("(2+3)*4", 20);
  expectValue("20-6/3", 18);
  expectValue("(12+8)*7-30", 110);
  expectValue("10-4-3", 3);       // left to right
  expectValue("10-(4-3)", 9);
  expectValue("24/4/2", 3);
  expectValue("(4+5)*(9-6)", 27);

  // Difficulty rules.
  expectInvalid("7/2");           // not exact
  expectInvalid("3-5");           // negative
  expectInvalid("13*14");         // both factors > 12
  expectInvalid("12*13");         // product > 150
  expectInvalid("8/0");
  expectInvalid("(1+2");
  expectInvalid("1+");

  // Generated problems.
  const int N = 20000;
  std::map<int, int> lengths;
  auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < N; i++) {
    MathProblem p;
    generateHardProblem(p, rnd);
    bool ok;
    long v = evaluateExpression(p.text, ok);
    CHECK(ok && v == p.answer, "%s answer mismatch", p.text);
    CHECK(p.answer >= 1 && p.answer <= 999, "%s answer %d out of range", p.text, p.answer);
    CHECK(strchr(p.text, '('), "%s has no brackets", p.text);
    CHECK(strlen(p.text) <= 16, "%s too long for the LCD", p.text);
    CHECK(strcmp(p.text, "(12+8)*7-30") != 0, "fallback problem used");
    lengths[(int)strlen(p.text)]++;
    if (i < 15) printf("  %-14s = %d\n", p.text, p.answer);
  }
  double ms = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - start).count();
  printf("Generated %d problems in %.1f ms (%.3f ms each on this PC)\n", N, ms, ms / N);

  if (failures) {
    printf("%d FAILURES\n", failures);
    return 1;
  }
  printf("All tests passed\n");
  return 0;
}
