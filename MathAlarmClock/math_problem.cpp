#include "math_problem.h"

#include <stdio.h>
#include <string.h>

// Difficulty limits. Tuned so a problem takes well under 30 seconds.
static const long MIN_NUMBER = 2;
static const long MAX_NUMBER = 25;
static const long MAX_SMALL_FACTOR = 12;  // one side of every multiply is <= 12
static const long MAX_PRODUCT = 150;
static const long MAX_DIVISOR = 12;
static const long MAX_QUOTIENT = 20;
static const long MIN_ANSWER = 1;
static const long MAX_ANSWER = 999;

namespace {

// Small recursive-descent parser:
//   expr   = term   { ('+' | '-') term }
//   term   = factor { ('*' | '/') factor }
//   factor = number | '(' expr ')'
struct Parser {
  const char *p;
  bool ok;

  long expr() {
    long value = term();
    while (ok && (*p == '+' || *p == '-')) {
      char op = *p++;
      long rhs = term();
      if (!ok) return 0;
      if (op == '+') {
        value += rhs;
      } else {
        value -= rhs;
        if (value < 0) ok = false;  // no negatives along the way
      }
    }
    return value;
  }

  long term() {
    long value = factor();
    while (ok && (*p == '*' || *p == '/')) {
      char op = *p++;
      long rhs = factor();
      if (!ok) return 0;
      if (op == '*') {
        long smaller = value < rhs ? value : rhs;
        if (smaller > MAX_SMALL_FACTOR || value * rhs > MAX_PRODUCT) {
          ok = false;
          return 0;
        }
        value *= rhs;
      } else {
        if (rhs < 2 || rhs > MAX_DIVISOR || value % rhs != 0 ||
            value / rhs > MAX_QUOTIENT) {
          ok = false;
          return 0;
        }
        value /= rhs;
      }
    }
    return value;
  }

  long factor() {
    if (*p == '(') {
      p++;
      long value = expr();
      if (*p != ')') {
        ok = false;
        return 0;
      }
      p++;
      return value;
    }
    if (*p < '0' || *p > '9') {
      ok = false;
      return 0;
    }
    long value = 0;
    while (*p >= '0' && *p <= '9') value = value * 10 + (*p++ - '0');
    return value;
  }
};

// Bracket layouts. 'n' = number, 'o' = operator.
const char *const SHAPES[] = {
    "(non)onon",  // (a+b)*c-d
    "no(non)on",  // a*(b+c)-d
    "nono(non)",  // a+b*(c-d)
    "(nonon)on",  // (a+b*c)/d
    "no(nonon)",  // a*(b+c-d)
    "(non)o(non)" // (a+b)*(c-d)
};
const int SHAPE_COUNT = sizeof(SHAPES) / sizeof(SHAPES[0]);
const char OPS[] = {'+', '-', '*', '/'};

void removeBrackets(const char *in, char *out) {
  while (*in) {
    if (*in != '(' && *in != ')') *out++ = *in;
    in++;
  }
  *out = '\0';
}

}  // namespace

long evaluateExpression(const char *expr, bool &ok) {
  Parser parser{expr, true};
  long value = parser.expr();
  if (*parser.p != '\0') parser.ok = false;  // leftover characters
  ok = parser.ok;
  return ok ? value : 0;
}

void generateHardProblem(MathProblem &out, RandomFn rnd) {
  char text[sizeof(out.text)];
  char flat[sizeof(out.text)];

  for (int attempt = 0; attempt < 200000; attempt++) {
    const char *shape = SHAPES[rnd(0, SHAPE_COUNT - 1)];
    char *w = text;
    bool hasMulDiv = false;
    bool hasAddSub = false;

    for (const char *s = shape; *s; s++) {
      if (*s == 'n') {
        w += sprintf(w, "%ld", rnd(MIN_NUMBER, MAX_NUMBER));
      } else if (*s == 'o') {
        char op = OPS[rnd(0, 3)];
        if (op == '*' || op == '/') hasMulDiv = true;
        else hasAddSub = true;
        *w++ = op;
      } else {
        *w++ = *s;
      }
    }
    *w = '\0';
    if (!hasMulDiv || !hasAddSub) continue;

    bool ok;
    long answer = evaluateExpression(text, ok);
    if (!ok || answer < MIN_ANSWER || answer > MAX_ANSWER) continue;

    // The brackets must matter: without them the problem must give a
    // different answer (or be invalid).
    removeBrackets(text, flat);
    bool flatOk;
    long flatAnswer = evaluateExpression(flat, flatOk);
    if (flatOk && flatAnswer == answer) continue;

    strcpy(out.text, text);
    out.answer = (int)answer;
    return;
  }

  // Practically unreachable, but never leave the alarm without a problem.
  strcpy(out.text, "(12+8)*7-30");
  out.answer = 110;
}
