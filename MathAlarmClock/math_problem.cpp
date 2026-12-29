#include "math_problem.h"

#include <stdio.h>
#include <string.h>

namespace {

// Bracket layouts. 'n' = number, 'o' = operator.
const char *const EASY_SHAPES[] = {"non"};
const char *const MEDIUM_SHAPES[] = {"nonon", "(non)on", "no(non)"};
const char *const HARD_SHAPES[] = {
    "(non)onon",   // (a+b)*c-d
    "no(non)on",   // a*(b+c)-d
    "nono(non)",   // a+b*(c-d)
    "(nonon)on",   // (a+b*c)/d
    "no(nonon)",   // a*(b+c-d)
    "(non)o(non)"  // (a+b)*(c-d)
};
const char *const VERY_HARD_SHAPES[] = {
    "(non)onono",    // (a+b)*c-d/e
    "no(non)onon",   // a*(b+c)-d/e
    "(non)o(non)on", // (a+b)*(c-d)+e
    "no(nonon)on",   // a*(b+c-d)/e
    "nono(non)on",   // a+b*(c-d)/e
    "no(no(non))on", // a*(b-(c+d))+e
    "(no(non))onon"  // (a*(b+c))/d-e
};
const char *const BRAIN_MELT_SHAPES[] = {
    "(non)onon",   "no(non)on",   "nono(non)",   "(nonon)on",
    "no(nonon)",   "(non)o(non)", "(non)onono",  "no(non)onon",
    "no(no(non))", "(no(non))on"};

#define SHAPES(list) list, (int)(sizeof(list) / sizeof(list[0]))

struct Rules {
  const char *name;
  long minNumber, maxNumber;
  long maxSmallFactor;  // one side of every multiply is at most this
  long maxProduct;
  long maxDivisor;
  long maxQuotient;
  long minAnswer, maxAnswer;
  const char *const *shapes;
  int shapeCount;
  bool needAddSub;  // at least one + or -
  bool needMulDiv;  // at least one * or /
  bool needBoth;    // at least one * and at least one /
  bool needBrackets;
  const char *fallback;  // used only if generation somehow fails
  int fallbackAnswer;
};

// Tuned so Easy to Hard take well under 30 seconds. Very Hard takes about
// 30-60 seconds and Brain Melt a minute or more.
const Rules RULES[DIFFICULTY_COUNT] = {
    // name        nums     small prod  div  quot  answer
    {"Easy",       2, 50,   10,   100,  10,  10,   1, 999,
     SHAPES(EASY_SHAPES),       false, false, false, false, "47+38", 85},
    {"Medium",     2, 20,   10,   100,  10,  12,   1, 999,
     SHAPES(MEDIUM_SHAPES),     true,  true,  false, false, "6*7+15", 57},
    {"Hard",       2, 25,   12,   150,  12,  20,   1, 999,
     SHAPES(HARD_SHAPES),       true,  true,  false, true,  "(12+8)*7-30", 110},
    {"Very Hard",  2, 30,   15,   300,  15,  30,   1, 999,
     SHAPES(VERY_HARD_SHAPES),  true,  true,  true,  true,  "(9+6)*8-84/7", 108},
    {"Brain Melt", 2, 99,   25,  2500,  25,  99, 100, 9999,
     SHAPES(BRAIN_MELT_SHAPES), true,  true,  true,  true,  "23*(84-47)+96/16", 857},
};

// No size limits. Used to check whether brackets change the answer.
const Rules ANY_SIZE = {"", 0, 0, 1000000, 1000000000, 1000000, 1000000000, 0, 0,
                        nullptr, 0, false, false, false, false, "", 0};

const Rules &rulesFor(int difficulty) {
  if (difficulty < 0 || difficulty >= DIFFICULTY_COUNT) difficulty = HARD;
  return RULES[difficulty];
}

// Small recursive-descent parser:
//   expr   = term   { ('+' | '-') term }
//   term   = factor { ('*' | '/') factor }
//   factor = number | '(' expr ')'
struct Parser {
  const char *p;
  bool ok;
  const Rules &r;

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
        if (smaller > r.maxSmallFactor || value * rhs > r.maxProduct) {
          ok = false;
          return 0;
        }
        value *= rhs;
      } else {
        if (rhs < 2 || rhs > r.maxDivisor || value % rhs != 0 ||
            value / rhs > r.maxQuotient) {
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
    while (*p >= '0' && *p <= '9') {
      value = value * 10 + (*p++ - '0');
      if (value > 100000) {
        ok = false;
        return 0;
      }
    }
    return value;
  }
};

const char OPS[] = {'+', '-', '*', '/'};

long evaluate(const char *expr, bool &ok, const Rules &r) {
  Parser parser{expr, true, r};
  long value = parser.expr();
  if (*parser.p != '\0') parser.ok = false;  // leftover characters
  ok = parser.ok;
  return ok ? value : 0;
}

// True if removing any single pair of brackets would still give the same
// answer, e.g. the brackets in (6/3)*5 or (2*(3+4)).
bool hasPointlessBrackets(const char *text, long answer) {
  int len = (int)strlen(text);
  for (int open = 0; open < len; open++) {
    if (text[open] != '(') continue;
    int depth = 0, close = open;
    for (; close < len; close++) {
      if (text[close] == '(') depth++;
      if (text[close] == ')' && --depth == 0) break;
    }
    char without[64];
    int w = 0;
    for (int i = 0; i < len; i++) {
      if (i != open && i != close) without[w++] = text[i];
    }
    without[w] = '\0';
    bool ok;
    long value = evaluate(without, ok, ANY_SIZE);
    // Not ok means an inexact division or a negative step: a different answer.
    if (ok && value == answer) return true;
  }
  return false;
}

}  // namespace

const char *difficultyName(int difficulty) { return rulesFor(difficulty).name; }

long evaluateExpression(const char *expr, bool &ok, int difficulty) {
  return evaluate(expr, ok, rulesFor(difficulty));
}

void generateProblem(MathProblem &out, int difficulty, RandomFn rnd) {
  const Rules &r = rulesFor(difficulty);
  char text[64];

  // Pick the layout and operators first, then try many sets of numbers for
  // them. Picking everything at once would favor + and -, because random
  // numbers rarely fit the * and / limits.
  for (int layout = 0; layout < 2000; layout++) {
    const char *shape = r.shapes[rnd(0, r.shapeCount - 1)];
    char ops[8];
    int opCount = 0;
    bool hasAddSub = false, hasMul = false, hasDiv = false;
    bool hasBrackets = strchr(shape, '(') != nullptr;
    for (const char *s = shape; *s; s++) {
      if (*s != 'o') continue;
      char op = OPS[rnd(0, 3)];
      if (op == '*') hasMul = true;
      else if (op == '/') hasDiv = true;
      else hasAddSub = true;
      ops[opCount++] = op;
    }
    if (r.needAddSub && !hasAddSub) continue;
    if (r.needMulDiv && !hasMul && !hasDiv) continue;
    if (r.needBoth && !(hasMul && hasDiv)) continue;
    if (r.needBrackets && !hasBrackets) continue;

    for (int attempt = 0; attempt < 500; attempt++) {
      char *w = text;
      int opIndex = 0;
      for (const char *s = shape; *s; s++) {
        if (*s == 'n') w += sprintf(w, "%ld", rnd(r.minNumber, r.maxNumber));
        else if (*s == 'o') *w++ = ops[opIndex++];
        else *w++ = *s;
      }
      *w = '\0';
      if ((int)strlen(text) > MAX_PROBLEM_LENGTH) continue;

      bool ok;
      long answer = evaluateExpression(text, ok, difficulty);
      if (!ok || answer < r.minAnswer || answer > r.maxAnswer) continue;

      // Every pair of brackets must change the answer.
      if (hasBrackets && hasPointlessBrackets(text, answer)) continue;

      strcpy(out.text, text);
      out.answer = (int)answer;
      return;
    }
  }

  // Practically unreachable, but never leave the alarm without a problem.
  strcpy(out.text, r.fallback);
  out.answer = r.fallbackAnswer;
}
