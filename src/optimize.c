#include "optimize.h"

#include <stdbool.h>
#include <stdlib.h>

#include "arithmetic.h"
#include "util.h"

static bool is_jump(Opcode op) { return op == OP_UJP || op == OP_TJP || op == OP_FJP; }
static bool is_unary(Opcode op) { return op == OP_NEG || op == OP_INC || op == OP_DEC || op == OP_NOT; }

static bool is_binary(Opcode op)
{
    switch (op) {
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE:
        return true;
    default:
        return false;
    }
}

/* Returns the comparison with the opposite result, or not if op is none. */
static Opcode opposite(Opcode op)
{
    switch (op) {
    case OP_EQ: return OP_NE;
    case OP_NE: return OP_EQ;
    case OP_LT: return OP_GE;
    case OP_GE: return OP_LT;
    case OP_GT: return OP_LE;
    case OP_LE: return OP_GT;
    default: return OP_NOT;
    }
}

/* ---- Replacing short sequences ---- */

/* The functions below look at the last instructions of the program, of which
 * available ones may be changed: nothing jumps between them. They return whether
 * they replaced them by fewer. Comments show the sequences, with the values on
 * the stack before them as x and y. */

static bool simplify_end(Program *p, int available);

/* ldc a, last */
static bool simplify_constant(Program *p)
{
    Instruction *last = &p->code[p->count - 1], *constant = last - 1;
    int32_t a = constant->a;
    if (is_unary(last->op)) {
        constant->a = calculate_unary(last->op, a);
        p->count--;
        return true;
    }
    switch (last->op) {
    case OP_TJP:
    case OP_FJP:
        if ((a != 0) == (last->op == OP_TJP)) { /* always jumps */
            *constant = *last;
            constant->op = OP_UJP;
            p->count--;
        } else {
            p->count -= 2;
        }
        return true;
    case OP_ADD:
    case OP_SUB:
        if (a == 0) { /* x + 0 */
            p->count -= 2;
            return true;
        }
        if (a == 1) { /* x + 1 */
            constant->op = last->op == OP_ADD ? OP_INC : OP_DEC;
            constant->a = 0;
            p->count--;
            return true;
        }
        return false;
    case OP_MULT:
    case OP_DIV:
        if (a == 1) /* x * 1 */
            p->count -= 2;
        return a == 1;
    case OP_EQ:
        if (a == 0) { /* x == 0 */
            constant->op = OP_NOT;
            p->count--;
        }
        return a == 0;
    default:
        return false;
    }
}

/* before, pop: a value that nobody uses. What can fail or has an effect stays. */
static bool simplify_pop(Program *p, int available)
{
    Instruction *pop = &p->code[p->count - 1], *before = pop - 1;
    switch (before->op) {
    case OP_LDC:
    case OP_LOD:
    case OP_LDA:
    case OP_DUP:
        p->count -= 2;
        return true;
    case OP_STK:
        before->op = OP_STI;
        p->count--;
        return true;
    case OP_LDI:
        *before = *pop;
        p->count--;
        return true;
    default:
        if (is_unary(before->op)) {
            *before = *pop;
            p->count--;
            return true;
        }
        if (!is_binary(before->op) || before->op == OP_DIV || before->op == OP_MOD)
            return false;
        /* Both operands are not used. Start with the second one. */
        Instruction second = *pop;
        int start = p->count - available;
        *before = *pop;
        p->count--;
        bool changed = false;
        while (simplify_end(p, p->count - start))
            changed = true;
        p->code[p->count++] = second;
        return changed;
    }
}

/* Tries all rules for the end of the program. */
static bool simplify_end(Program *p, int available)
{
    Instruction *last = &p->code[p->count - 1];
    if (available >= 4 && last->op == OP_IDX && last[-1].op == OP_LDC && last[-2].op == OP_LDC && last[-3].op == OP_LDA) {
        /* lda b o, ldc length, ldc i, idx */
        int32_t length = last[-2].a, i = last[-1].a;
        if (i < 0 || i >= length)
            return false; /* an error, if the program gets there */
        last[-3].b += i;
        p->count -= 3;
        return true;
    }
    if (available >= 3) {
        int32_t result;
        if (is_binary(last->op) && last[-1].op == OP_LDC && last[-2].op == OP_LDC &&
            calculate(last->op, last[-2].a, last[-1].a, &result)) {
            last[-2].a = result;
            p->count -= 2;
            return true;
        }
        if ((last->op == OP_TJP || last->op == OP_FJP) && last[-1].op == OP_NE && last[-2].op == OP_LDC && last[-2].a == 0) {
            last[-2] = *last; /* x != 0 as a condition */
            p->count -= 2;
            return true;
        }
        if (last->op == OP_LDI && last[-1].op == OP_DUP && last[-2].op == OP_LDA) {
            last[-1] = last[-2];
            last[-1].op = OP_LOD;
            p->count--;
            return true;
        }
    }
    if (available < 2)
        return false;
    if (last[-1].op == OP_LDC && simplify_constant(p))
        return true;
    if (last->op == OP_POP)
        return simplify_pop(p, available);
    if (last->op == OP_LDI && last[-1].op == OP_LDA) {
        last[-1].op = OP_LOD;
        p->count--;
        return true;
    }
    if (last->op == OP_NOT && opposite(last[-1].op) != OP_NOT) {
        last[-1].op = opposite(last[-1].op);
        p->count--;
        return true;
    }
    if ((last->op == OP_TJP || last->op == OP_FJP) && last[-1].op == OP_NOT) {
        last[-1] = *last;
        last[-1].op = last->op == OP_TJP ? OP_FJP : OP_TJP;
        p->count--;
        return true;
    }
    return false;
}

/* Builds the program again, instruction by instruction, and simplifies its end
 * after each one. Because the results of rules are simplified again, this folds
 * nested expressions from the inside. The code only gets shorter, so it can be
 * rebuilt in place. Returns whether anything changed. */
static bool simplify_sequences(Program *p)
{
    int count = p->count;
    int *moved_to = xrealloc(NULL, (size_t)count * sizeof *moved_to);
    bool *is_target = xrealloc(NULL, (size_t)count * sizeof *is_target);
    for (int i = 0; i < count; i++)
        is_target[i] = false;
    for (int i = 0; i < count; i++)
        if (is_jump(p->code[i].op))
            is_target[p->code[i].a] = true;
    for (int i = 0; i < p->function_count; i++)
        is_target[p->functions[i].entry] = true;

    p->count = 0;
    int start = 0; /* of the instructions behind the latest target */
    for (int i = 0; i < count; i++) {
        moved_to[i] = p->count;
        if (is_target[i])
            start = p->count;
        p->code[p->count++] = p->code[i];
        while (p->count > start && simplify_end(p, p->count - start))
            ;
    }

    for (int i = 0; i < p->count; i++)
        if (is_jump(p->code[i].op))
            p->code[i].a = moved_to[p->code[i].a];
    for (int i = 0; i < p->function_count; i++)
        p->functions[i].entry = moved_to[p->functions[i].entry];
    free(moved_to);
    free(is_target);
    return p->count != count;
}

void optimize(Program *program)
{
    while (simplify_sequences(program))
        ;
}
