/* The arithmetic of U-code. The machine and the optimizer share it, so that
 * they agree about every result. */
#ifndef ARITHMETIC_H
#define ARITHMETIC_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ucode.h"

/* Arithmetic wraps around at 32 bits. In C, that is only defined for unsigned
 * numbers. */
static inline int32_t wrap(uint32_t value)
{
    int32_t result;
    memcpy(&result, &value, sizeof result);
    return result;
}

/* Calculates x op y and stores the result. Returns false for a division by 0. */
static inline bool calculate(Opcode op, int32_t x, int32_t y, int32_t *result)
{
    switch (op) {
    case OP_ADD: *result = wrap((uint32_t)x + (uint32_t)y); break;
    case OP_SUB: *result = wrap((uint32_t)x - (uint32_t)y); break;
    case OP_MULT: *result = wrap((uint32_t)((uint64_t)(uint32_t)x * (uint32_t)y)); break;
    case OP_DIV:
    case OP_MOD:
        if (y == 0)
            return false;
        if (y == -1) /* INT32_MIN / -1 is undefined in C */
            *result = op == OP_DIV ? wrap(0 - (uint32_t)x) : 0;
        else
            *result = op == OP_DIV ? x / y : x % y;
        break;
    case OP_EQ: *result = x == y; break;
    case OP_NE: *result = x != y; break;
    case OP_LT: *result = x < y; break;
    case OP_LE: *result = x <= y; break;
    case OP_GT: *result = x > y; break;
    default: *result = x >= y; break;
    }
    return true;
}

/* Calculates neg, inc, dec or not. */
static inline int32_t calculate_unary(Opcode op, int32_t x)
{
    switch (op) {
    case OP_NEG: return wrap(0 - (uint32_t)x);
    case OP_INC: return wrap((uint32_t)x + 1);
    case OP_DEC: return wrap((uint32_t)x - 1);
    default: return !x;
    }
}

#endif
