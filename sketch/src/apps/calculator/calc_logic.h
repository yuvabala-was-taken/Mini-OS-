// Calculator arithmetic, separated from input and rendering so it can be
// unit-tested on a desktop.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

typedef uint8_t CalcOp;
enum { CALC_ADD, CALC_SUB, CALC_MUL, CALC_DIV, CALC_OP_COUNT };

// Integer arithmetic on 32-bit longs, exactly as in the original sketch:
// division truncates toward zero and division by zero yields 0. Overflow
// wraps (two's complement on the AVR).
static inline int32_t calc_apply(int32_t a, uint8_t op, int32_t b) {
  switch (op) {
    case CALC_ADD: return (int32_t)((uint32_t)a + (uint32_t)b);
    case CALC_SUB: return (int32_t)((uint32_t)a - (uint32_t)b);
    case CALC_MUL: return (int32_t)((uint32_t)a * (uint32_t)b);
    case CALC_DIV:
      if (b == 0) return 0;
      if (a == INT32_MIN && b == -1) return INT32_MIN;  // would trap on a PC
      return a / b;
  }
  return 0;
}

// Operator selection wraps in both directions (+ - * /).
static inline uint8_t calc_nextOp(uint8_t op, int8_t step) {
  return (uint8_t)((op + step + CALC_OP_COUNT) % CALC_OP_COUNT);
}
