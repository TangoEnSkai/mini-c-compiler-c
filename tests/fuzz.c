/* A fuzzer: changes programs at random and puts them through all stages of the
 * compiler.
 *
 * usage: fuzz SECONDS SEED FILE...
 *
 * It fails if a stage crashes, hangs or triggers a sanitizer, if the generated
 * code does not keep the stack balanced, if running it uses memory in a way that
 * only a mistake in the code generator can explain, or if optimized code behaves
 * differently. The program that caused the failure is written to fuzz-failure.mc.
 * It reads the numbers in program_input.
 */
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../src/codegen.h"
#include "../src/optimize.h"
#include "../src/parser.h"
#include "../src/scanner.h"
#include "../src/sema.h"
#include "../src/util.h"
#include "../src/vm.h"

enum { MAX_INPUT = 4096, MAX_CORPUS = 2000, MAX_JUMPS = 2000, HANG_SECONDS = 20 };

typedef struct {
    char *text;
    size_t length;
} Input;

/* ---- Random numbers (xorshift) ---- */

static uint64_t random_state;

static size_t below(size_t limit)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return limit ? (size_t)(random_state >> 11) % limit : 0;
}

/* ---- Reporting ---- */

static Input current;

static void save_current_input(void)
{
    int file = open("fuzz-failure.mc", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file < 0 || write(file, current.text, current.length) < 0)
        return;
    close(file);
}

static void on_signal(int number)
{
    static const char message[] = "fuzz: the program that failed is in fuzz-failure.mc\n";
    save_current_input();
    if (write(STDERR_FILENO, message, sizeof message - 1) < 0)
        _exit(2);
    signal(number, SIG_DFL);
    raise(number);
}

static void check(bool condition, const char *message)
{
    if (condition)
        return;
    fprintf(stderr, "fuzz: %s\n", message);
    abort();
}

/* Makes the sanitizers end the program with a signal. */
const char *__asan_default_options(void);
const char *__asan_default_options(void) { return "abort_on_error=1:handle_abort=0:handle_segv=0"; }
const char *__ubsan_default_options(void);
const char *__ubsan_default_options(void) { return "abort_on_error=1:print_stacktrace=1:handle_abort=0:handle_segv=0"; }

/* ---- Checking the generated code ---- */

/* Returns by how many words an instruction changes the height of the stack, and
 * stores how many it needs. */
static int stack_effect(const Instruction *i, const Program *p, int *needs)
{
    switch (i->op) {
    case OP_LDC: case OP_LOD: case OP_LDA: case OP_READ:
        *needs = 0;
        return 1;
    case OP_STR: case OP_POP: case OP_TJP: case OP_FJP: case OP_WRITE: case OP_RETV:
        *needs = 1;
        return -1;
    case OP_LDI: case OP_NEG: case OP_INC: case OP_DEC: case OP_NOT:
        *needs = 1;
        return 0;
    case OP_DUP:
        *needs = 1;
        return 1;
    case OP_IDX:
        *needs = 3;
        return -2;
    case OP_STI:
        *needs = 2;
        return -2;
    case OP_UJP: case OP_RET: case OP_BGN: case OP_END: case OP_PROC:
        *needs = 0;
        return 0;
    case OP_CALL:
        *needs = p->code[p->functions[i->a].entry].a;
        return p->functions[i->a].has_result - *needs;
    default: /* stk and the binary operators */
        *needs = 2;
        return -1;
    }
}

/* Checks that the height of the stack is the same however an instruction is
 * reached, that no instruction takes more than there is, that every return finds
 * the stack empty, and that variables lie inside the reserved memory. */
static void check_code(const Program *p)
{
    int *heights = xrealloc(NULL, (size_t)p->count * sizeof *heights);
    for (int i = 0; i < p->count; i++)
        heights[i] = -1;
    const Instruction *proc = NULL;
    int height = 0;
    for (int i = 0; i < p->count; i++) {
        const Instruction *instruction = &p->code[i];
        if (instruction->op == OP_PROC) {
            proc = instruction;
            height = 0;
        }
        /* After an unconditional jump, the height is known from a jump to here, or
         * the code is never reached. */
        if (height < 0)
            height = heights[i];
        if (height < 0)
            continue;
        check(heights[i] < 0 || heights[i] == height, "the height of the stack depends on the path");
        heights[i] = height;

        if (instruction->op == OP_LOD || instruction->op == OP_STR || instruction->op == OP_LDA) {
            int words = instruction->a == BLOCK_GLOBAL ? p->code[0].a : proc->a + proc->b;
            check(0 <= instruction->b && instruction->b < words, "a variable lies outside of its block");
        }
        int needs;
        int effect = stack_effect(instruction, p, &needs);
        check(height >= needs, "an instruction takes more than there is on the stack");
        height += effect;
        if (instruction->op == OP_UJP || instruction->op == OP_TJP || instruction->op == OP_FJP) {
            check(0 <= instruction->a && instruction->a < p->count, "a jump leaves the program");
            check(heights[instruction->a] < 0 || heights[instruction->a] == height,
                  "the height of the stack depends on the path");
            heights[instruction->a] = height;
        }
        if (instruction->op == OP_RET || instruction->op == OP_RETV)
            check(height == 0, "values are left on the stack at a return");
        if (instruction->op == OP_RET || instruction->op == OP_RETV || instruction->op == OP_UJP ||
            instruction->op == OP_END)
            height = -1;
    }
    free(heights);
}

/* ---- Running one input ---- */

static FILE *null_output;

/* What every program reads. It is always the same, so that the program alone is
 * enough to repeat a failure. The first numbers make samples/sort.mc sort five
 * numbers. The last one is too large, which is an error. */
static char program_input[] = "5 3 -1 4 1 -5 0 2 +7\t10\n100 -2147483648 2147483647 1 0 2147483648";

typedef struct {
    RunResult result;
    char *output, *errors;
} Outcome;

/* Checks and runs a program. */
static Outcome run_code(const Program *program, const Source *source)
{
    check_code(program);
    print_program(null_output, program);

    Outcome outcome;
    size_t length, errors_length;
    FILE *in = fmemopen(program_input, sizeof program_input - 1, "r");
    FILE *out = open_memstream(&outcome.output, &length);
    FILE *errors = open_memstream(&outcome.errors, &errors_length);
    check(in && out && errors, "cannot open a file");
    /* Tracing is slow, so only some programs are. Which ones depends on nothing else, as above. */
    FILE *trace = program->count % 16 == 0 ? null_output : NULL;
    outcome.result = run_program(program, &(RunOptions){.in = in,
                                                        .out = out,
                                                        .errors = errors,
                                                        .trace = trace,
                                                        .source = *source,
                                                        .max_jumps = MAX_JUMPS});
    fclose(in);
    fclose(out);
    fclose(errors);
    check(!strstr(outcome.errors, "internal error"), outcome.errors);
    return outcome;
}

static void free_outcome(Outcome *outcome)
{
    free(outcome->output);
    free(outcome->errors);
}

/* Checks that optimizing a program does not change what it does. Two things may
 * differ: the optimized program needs fewer jumps, and less memory. */
static void check_optimizer(Program *program, const Source *source)
{
    Outcome before = run_code(program, source);
    int count = program->count;
    optimize(program);
    check(program->count <= count, "the optimizer made the program longer");
    Outcome after = run_code(program, source);
    if (before.result != RUN_STOPPED && !strstr(before.errors, "stack overflow")) {
        check(before.result == after.result, "the optimized program ends differently");
        check(strcmp(before.output, after.output) == 0, "the optimized program prints something else");
        check(strcmp(before.errors, after.errors) == 0, "the optimized program has another error");
    }
    free_outcome(&before);
    free_outcome(&after);
}

/* Puts the current input through all stages. Returns whether it is valid. */
static bool run_input(void)
{
    alarm(HANG_SECONDS);
    Arena arena = {0};
    Source source = {.file = "fuzz", .text = current.text, .length = current.length};
    Diag diag = {.source = source, .out = null_output};
    Scanner scanner;
    scanner_init(&scanner, &diag, &arena);
    Node *tree = parse(&scanner, null_output);
    check((tree != NULL) == (diag.errors == 0), "the parser failed without an error message");

    ProgramInfo info;
    bool valid = tree && check_program(tree, &diag, &arena, &info);
    if (tree)
        print_tree(null_output, tree);
    if (valid) {
        Program program = generate_code(tree, &info);
        check_optimizer(&program, &source);
        program_free(&program);
    }
    arena_free(&arena);
    return valid;
}

/* ---- Changing inputs ---- */

static Input corpus[MAX_CORPUS];
static size_t corpus_count;

static void add_to_corpus(const char *text, size_t length)
{
    size_t at = corpus_count < MAX_CORPUS ? corpus_count++ : below(MAX_CORPUS);
    corpus[at].text = xrealloc(corpus[at].text, length + 1);
    memcpy(corpus[at].text, text, length);
    corpus[at].length = length;
}

/* Replaces a range of the current input. */
static void splice(size_t at, size_t removed, const char *text, size_t length)
{
    if (current.length - removed + length > MAX_INPUT)
        return;
    memmove(current.text + at + length, current.text + at + removed, current.length - at - removed);
    memcpy(current.text + at, text, length);
    current.length = current.length - removed + length;
}

static bool is_word(char c)
{
    return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || ('0' <= c && c <= '9') || c == '_';
}

/* Finds a token-like range of a text: a word, or a single character. */
static size_t pick_token(const Input *input, size_t *start)
{
    size_t at = below(input->length), end = at;
    while (at > 0 && is_word(input->text[at]) && is_word(input->text[at - 1]))
        at--;
    while (end < input->length && is_word(input->text[end]))
        end++;
    *start = at;
    return end > at ? end - at : 1;
}

static void mutate(void)
{
    static const char *const numbers[] = {"0", "1", "2147483647", "2147483648", "0x7fffffff", "08", "1000000", "3"};
    static const char *const snippets[] = {"{", "}", "(", ")", ";", "/*", "*/", "//", "\n", "int x;", "int a[3];",
                                           "return x;", "write(x);", "else ;", "if (x)", "while (x--)", "f(x)", "a[x]",
                                           "read()", "x = read();"};
    char text[256];
    size_t at, length = 0, start;
    const Input *other = &corpus[below(corpus_count)];
    if (current.length == 0) {
        splice(0, 0, other->text, other->length);
        return;
    }
    switch (below(8)) {
    case 0: { /* replace a token by one from any input */
        size_t removed = pick_token(&current, &at);
        length = pick_token(other, &start);
        if (other->length > 0 && length <= sizeof text) {
            memcpy(text, other->text + start, length);
            splice(at, removed, text, length);
        }
        break;
    }
    case 1: { /* replace a token by an operator or a keyword */
        const char *spelling = token_spelling[below(TOKEN_COUNT)];
        size_t removed = pick_token(&current, &at);
        splice(at, below(2) ? removed : 0, spelling, strlen(spelling));
        break;
    }
    case 2: { /* replace a token by a number */
        const char *number = numbers[below(sizeof numbers / sizeof *numbers)];
        size_t removed = pick_token(&current, &at);
        splice(at, removed, number, strlen(number));
        break;
    }
    case 3: { /* insert something */
        const char *snippet = snippets[below(sizeof snippets / sizeof *snippets)];
        splice(below(current.length), 0, snippet, strlen(snippet));
        break;
    }
    case 4: /* remove a token */
        length = pick_token(&current, &at);
        splice(at, length, "", 0);
        break;
    case 5: /* remove a range */
        at = below(current.length);
        length = 1 + below(64);
        splice(at, length < current.length - at ? length : current.length - at, "", 0);
        break;
    case 6: /* copy a range from any input */
        start = below(other->length);
        length = below(sizeof text);
        length = length < other->length - start ? length : other->length - start;
        memcpy(text, other->text + start, length);
        splice(below(current.length), 0, text, length);
        break;
    default: /* change a byte */
        current.text[below(current.length)] = (char)below(256);
        break;
    }
}

/* ---- Main ---- */

static void read_input(const char *name)
{
    char text[MAX_INPUT];
    FILE *file = fopen(name, "rb");
    if (!file) {
        perror(name);
        exit(2);
    }
    size_t length = fread(text, 1, sizeof text, file);
    fclose(file);
    add_to_corpus(text, length);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: fuzz SECONDS SEED FILE...\n");
        return 2;
    }
    double seconds = atof(argv[1]);
    random_state = 88172645463325252u ^ strtoull(argv[2], NULL, 10);
    for (int i = 3; i < argc; i++)
        read_input(argv[i]);
    size_t seeds = corpus_count;

    static const int signals[] = {SIGABRT, SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGALRM, SIGTRAP};
    for (size_t i = 0; i < sizeof signals / sizeof *signals; i++)
        signal(signals[i], on_signal);
    null_output = fopen("/dev/null", "w");
    current.text = xrealloc(NULL, MAX_INPUT);

    long count = 0, valid = 0;
    time_t start = time(NULL);
    while (difftime(time(NULL), start) < seconds || count < (long)seeds) {
        const Input *origin = &corpus[count < (long)seeds ? (size_t)count : below(corpus_count)];
        memcpy(current.text, origin->text, origin->length);
        current.length = origin->length;
        if (count >= (long)seeds)
            for (size_t n = 1 + below(5); n > 0; n--)
                mutate();
        count++;
        if (run_input()) {
            valid++;
            add_to_corpus(current.text, current.length);
        }
    }
    printf("%ld programs, %ld of them valid\n", count, valid);
    return 0;
}
