#include "vm.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "arithmetic.h"
#include "util.h"

enum {
    MEMORY_WORDS = 4 * 1024 * 1024,
    MAX_CALLS = 250000 /* that are active at the same time */
};

typedef struct {
    int return_to; /* the instruction to continue with */
    int base;      /* of the caller */
} Call;

/* The memory holds the global variables, followed by the parameters, local
 * variables and temporary values of every active call. */
typedef struct {
    int32_t *memory;
    int top;  /* number of words in use */
    int base; /* where the variables of the current call start */
    Call *calls;
    int call_count, call_capacity;
    int *labels;     /* of the instructions, for the trace */
    char error[100]; /* message, or empty */
} Machine;

static void fail(Machine *m, const char *format, ...) PRINTF_LIKE(2, 3);

static void fail(Machine *m, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(m->error, sizeof m->error, format, args);
    va_end(args);
}

/* Returns a word of the memory. Every access goes through this function. */
static int32_t *word(Machine *m, int64_t address)
{
    static int32_t none;
    if (0 <= address && address < MEMORY_WORDS)
        return &m->memory[address];
    fail(m, "internal error: invalid address"); /* a mistake in the code generator */
    return &none;
}

static void push(Machine *m, int32_t value)
{
    if (m->top == MEMORY_WORDS)
        fail(m, "stack overflow");
    else
        *word(m, m->top++) = value;
}

static int32_t pop(Machine *m) { return *word(m, --m->top); }

static int64_t variable_address(const Machine *m, const Instruction *i)
{
    return (i->a == BLOCK_GLOBAL ? 0 : (int64_t)m->base) + i->b;
}

/* Reserves words for variables and clears them. */
static void reserve(Machine *m, int words)
{
    if (words > MEMORY_WORDS - m->top) {
        fail(m, "stack overflow");
        return;
    }
    memset(m->memory + m->top, 0, (size_t)words * sizeof *m->memory);
    m->top += words;
}

/* Reads a decimal number, which may follow white space. */
static int32_t read_number(Machine *m, FILE *in)
{
    int c;
    do
        c = getc(in);
    while (c == ' ' || ('\t' <= c && c <= '\r'));
    if (c == EOF) {
        fail(m, "no input left to read");
        return 0;
    }
    bool is_negative = c == '-';
    if (c == '-' || c == '+')
        c = getc(in);
    if (c < '0' || c > '9') {
        fail(m, "the input is not a number");
        return 0;
    }
    int64_t value = 0, limit = (int64_t)INT32_MAX + is_negative;
    for (; '0' <= c && c <= '9'; c = getc(in))
        if (value <= limit)
            value = value * 10 + (c - '0');
    ungetc(c, in);
    if (value > limit)
        fail(m, "the number in the input is too large");
    return value > limit ? 0 : (int32_t)(is_negative ? -value : value);
}

/* Prints where the active calls were made, the latest first. Of a deep recursion,
 * only both ends are shown. */
static void print_calls(const Machine *m, const Program *program, const RunOptions *options)
{
    enum { MAX_SHOWN = 5 }; /* at each end */
    /* The first call is that of main, which is not in the source. */
    for (int i = m->call_count - 1; i > 0; i--) {
        int latest = m->call_count - 1 - i;
        if (latest == MAX_SHOWN && i > MAX_SHOWN + 1) {
            fprintf(options->errors, "%s: note: %d more calls\n", options->source.file, i - MAX_SHOWN);
            i = MAX_SHOWN;
        }
        const Instruction *call = &program->code[m->calls[i].return_to - 1];
        fprintf(options->errors, "%s:%d:%d: note: '%s' was called here\n", options->source.file, call->pos.line,
                call->pos.column, program->functions[call->a].name);
    }
}

/* Returns how many of the words that belong to the current call are variables. The
 * others are temporary values. */
static int count_variables(const Machine *m, const Program *program, const Instruction *next)
{
    /* The call exists already before proc, but the words are still those of the caller. */
    int count = m->call_count - (next->op == OP_PROC);
    if (count == 0)
        return next->op == OP_BGN ? 0 : program->code[0].a; /* global variables */
    const Instruction *call = &program->code[m->calls[count - 1].return_to - 1];
    const Instruction *proc = &program->code[program->functions[call->a].entry];
    return proc->a + proc->b;
}

/* Prints an instruction, and the words of the current call: [variables] temporary
 * values. Of many words, it prints the first variables and the last values. */
static void print_step(const Machine *m, const Program *program, int i, FILE *out)
{
    enum { MAX_SHOWN = 8, STACK_COLUMN = 42 };
    const Instruction *instruction = &program->code[i];
    int width = fprintf(out, "%d:%d", instruction->pos.line, instruction->pos.column);
    width += fprintf(out, "%*s", width < 8 ? 8 - width : 1, "");
    width += print_instruction(out, program, i, m->labels);
    fprintf(out, "%*s[", width < STACK_COLUMN ? STACK_COLUMN - width : 1, "");

    const int32_t *words = m->memory + m->base;
    int variables = count_variables(m, program, instruction), count = m->top - m->base;
    for (int k = 0; k < variables && k < MAX_SHOWN; k++)
        fprintf(out, k ? " %d" : "%d", (int)words[k]);
    fputs(variables > MAX_SHOWN ? " ...]" : "]", out);
    int first = count - variables > MAX_SHOWN ? count - MAX_SHOWN : variables;
    if (first > variables)
        fputs(" ...", out);
    for (int k = first; k < count; k++)
        fprintf(out, " %d", (int)words[k]);
    fputc('\n', out);
}

/* Counts a jump, if there is a limit. Every endless loop or recursion contains a
 * call or a jump backwards. Returns false at the limit. */
static bool may_jump(const RunOptions *options, int64_t *jumps, int from, int to)
{
    return !options->max_jumps || to >= from || ++*jumps <= options->max_jumps;
}

static RunResult execute(Machine *m, const Program *program, const RunOptions *options)
{
    int next = 0;
    int64_t jumps = 0;
    for (;;) {
        const Instruction *i = &program->code[next++];
        int32_t x, y;
        if (m->labels)
            print_step(m, program, next - 1, options->trace);
        switch (i->op) {
        case OP_BGN:
            reserve(m, i->a);
            break;
        case OP_END:
            return RUN_FINISHED;
        case OP_CALL:
            if (m->call_count == MAX_CALLS) {
                fail(m, "stack overflow");
                break;
            }
            if (options->max_jumps && ++jumps > options->max_jumps)
                return RUN_STOPPED;
            GROW(m->calls, m->call_count, m->call_capacity);
            m->calls[m->call_count++] = (Call){.return_to = next, .base = m->base};
            next = program->functions[i->a].entry;
            break;
        case OP_PROC: /* the caller has pushed the parameters */
            m->base = m->top - i->a;
            reserve(m, i->b);
            break;
        case OP_RET:
        case OP_RETV: {
            int32_t result = i->op == OP_RETV ? pop(m) : 0;
            Call call = m->calls[--m->call_count];
            m->top = m->base;
            m->base = call.base;
            next = call.return_to;
            if (i->op == OP_RETV)
                push(m, result);
            break;
        }
        case OP_LDC:
            push(m, i->a);
            break;
        case OP_LOD:
            push(m, *word(m, variable_address(m, i)));
            break;
        case OP_STR:
            *word(m, variable_address(m, i)) = pop(m);
            break;
        case OP_LDA:
            push(m, (int32_t)variable_address(m, i));
            break;
        case OP_IDX: {
            int32_t index = pop(m), length = pop(m), address = pop(m);
            if (index < 0 || index >= length)
                fail(m, "index %d is outside of the array, which has the length %d", (int)index, (int)length);
            else
                push(m, address + index);
            break;
        }
        case OP_LDI:
            push(m, *word(m, pop(m)));
            break;
        case OP_STI:
        case OP_STK:
            x = pop(m);
            *word(m, pop(m)) = x;
            if (i->op == OP_STK)
                push(m, x);
            break;
        case OP_DUP:
            x = pop(m);
            push(m, x);
            push(m, x);
            break;
        case OP_POP:
            pop(m);
            break;
        case OP_NEG:
        case OP_INC:
        case OP_DEC:
        case OP_NOT:
            push(m, calculate_unary(i->op, pop(m)));
            break;
        case OP_TJP:
        case OP_FJP:
            if ((pop(m) != 0) != (i->op == OP_TJP))
                break;
            /* fall through */
        case OP_UJP:
            if (!may_jump(options, &jumps, next, i->a))
                return RUN_STOPPED;
            next = i->a;
            break;
        case OP_READ:
            push(m, read_number(m, options->in));
            break;
        case OP_WRITE:
            fprintf(options->out, "%d\n", (int)pop(m));
            if (options->trace)
                fflush(options->out); /* so that the number appears between the right steps */
            if (ferror(options->out)) /* nobody would see what else the program does */
                return RUN_NO_OUTPUT;
            break;
        default:
            y = pop(m);
            x = pop(m);
            if (calculate(i->op, x, y, &x))
                push(m, x);
            else
                fail(m, "division by zero");
            break;
        }
        if (m->error[0]) {
            fflush(options->out); /* so that the error comes last */
            print_message(options->errors, &options->source, i->pos, "runtime error", "%s", m->error);
            print_calls(m, program, options);
            return RUN_FAILED;
        }
    }
}

RunResult run_program(const Program *program, const RunOptions *options)
{
    Machine m = {0};
    m.memory = xrealloc(NULL, MEMORY_WORDS * sizeof *m.memory);
    if (options->trace)
        m.labels = number_labels(program);
    RunResult result = execute(&m, program, options);
    free(m.memory);
    free(m.calls);
    free(m.labels);
    return result;
}
