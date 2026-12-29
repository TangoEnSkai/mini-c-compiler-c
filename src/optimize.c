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

/* ---- Jumps ---- */

/* Replaces jumps to jumps, and jumps to a return. Returns whether anything
 * changed. */
static bool shorten_jumps(Program *p)
{
    enum { MAX_STEPS = 100 }; /* an endless loop can consist of jumps only */
    bool changed = false;
    for (int i = 0; i < p->count; i++) {
        Instruction *jump = &p->code[i];
        if (!is_jump(jump->op))
            continue;
        int target = jump->a, steps = 0;
        while (p->code[target].op == OP_UJP && steps < MAX_STEPS) {
            target = p->code[target].a;
            steps++;
        }
        if (steps == MAX_STEPS)
            continue;
        changed |= target != jump->a;
        jump->a = target;
        if (jump->op == OP_UJP && (p->code[target].op == OP_RET || p->code[target].op == OP_RETV)) {
            *jump = p->code[target];
            changed = true;
        }
    }
    return changed;
}

/* ---- Removing code ---- */

/* Marks all instructions that can be reached from the start of the program. */
static void find_reached(const Program *p, bool *is_reached)
{
    int *waiting = xrealloc(NULL, ((size_t)p->count + 1) * sizeof *waiting), count = 0;
    waiting[count++] = 0;
    is_reached[0] = true;
    while (count > 0) {
        int i = waiting[--count];
        const Instruction *instruction = &p->code[i];
        Opcode op = instruction->op;
        int next[2], next_count = 0;
        if (is_jump(op))
            next[next_count++] = instruction->a;
        else if (op == OP_CALL)
            next[next_count++] = p->functions[instruction->a].entry;
        if (op != OP_UJP && op != OP_RET && op != OP_RETV && op != OP_END)
            next[next_count++] = i + 1;
        while (next_count > 0) {
            int n = next[--next_count];
            if (!is_reached[n]) {
                is_reached[n] = true;
                waiting[count++] = n;
            }
        }
    }
    free(waiting);
}

/* Removes the functions whose code is removed, and numbers the others again. */
static void remove_functions(Program *p, const bool *is_kept)
{
    int *numbers = xrealloc(NULL, (size_t)p->function_count * sizeof *numbers), count = 0;
    for (int i = 0; i < p->function_count; i++) {
        numbers[i] = count;
        if (is_kept[p->functions[i].entry])
            p->functions[count++] = p->functions[i];
    }
    p->function_count = count;
    for (int i = 0; i < p->count; i++)
        if (is_kept[i] && p->code[i].op == OP_CALL)
            p->code[i].a = numbers[p->code[i].a];
    free(numbers);
}

/* Removes code that is never reached, jumps to the next instruction, and returns
 * in front of a return. Returns whether anything changed. */
static bool remove_code(Program *p)
{
    bool *is_kept = xrealloc(NULL, (size_t)p->count * sizeof *is_kept);
    int *moved_to = xrealloc(NULL, ((size_t)p->count + 1) * sizeof *moved_to);
    for (int i = 0; i < p->count; i++)
        is_kept[i] = false;
    find_reached(p, is_kept);

    /* From the end, because it matters what is left between a jump and its target.
     * Until the new places are known, moved_to counts from the end. */
    bool changed = false;
    int kept = 0;
    Opcode next = OP_END; /* the instruction behind, of those that are kept */
    moved_to[p->count] = 0;
    for (int i = p->count - 1; i >= 0; i--) {
        Instruction *instruction = &p->code[i];
        if (is_kept[i] && is_jump(instruction->op) && instruction->a > i && moved_to[instruction->a] == kept) {
            changed = true;
            if (instruction->op == OP_UJP)
                is_kept[i] = false;
            else
                instruction->op = OP_POP; /* the condition */
        }
        if ((instruction->op == OP_RET || instruction->op == OP_RETV) && next == instruction->op)
            is_kept[i] = false;
        if (is_kept[i])
            next = instruction->op;
        kept += is_kept[i];
        moved_to[i] = kept;
    }
    changed |= kept != p->count;

    remove_functions(p, is_kept);
    for (int i = 0; i < p->function_count; i++)
        p->functions[i].entry = kept - moved_to[p->functions[i].entry];
    int count = 0;
    for (int i = 0; i < p->count; i++) {
        if (!is_kept[i])
            continue;
        p->code[count] = p->code[i];
        if (is_jump(p->code[count].op))
            p->code[count].a = kept - moved_to[p->code[count].a];
        else if (p->code[count].op == OP_POP)
            p->code[count].a = 0;
        count++;
    }
    p->count = count;
    free(is_kept);
    free(moved_to);
    return changed;
}

void optimize(Program *program)
{
    bool changed;
    do {
        changed = simplify_sequences(program);
        changed |= shorten_jumps(program);
        changed |= remove_code(program);
    } while (changed);
}
