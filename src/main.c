/* The command line of the Mini-C compiler. */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "ast.h"
#include "codegen.h"
#include "diag.h"
#include "optimize.h"
#include "parser.h"
#include "scanner.h"
#include "sema.h"
#include "ucode.h"
#include "util.h"
#include "vm.h"

enum { EXIT_OK = 0, EXIT_COMPILE_ERROR = 1, EXIT_USAGE = 2, EXIT_RUNTIME_ERROR = 3 };

/* What to do with the program: run it, or print the result of a stage. */
typedef enum { RUN, EMIT_TOKENS, EMIT_RULES, EMIT_AST, EMIT_UCODE } Action;

static const struct {
    const char *option;
    Action action;
} emit_options[] = {
    {"--emit=tokens", EMIT_TOKENS},
    {"--emit=rules", EMIT_RULES},
    {"--emit=ast", EMIT_AST},
    {"--emit=ucode", EMIT_UCODE},
};

typedef struct {
    Action action;
    const char *input, *output;
    bool hides_warnings, optimizes, traces;
} Options;

static const char usage[] = "usage: minic [--emit=STAGE | --trace] [-o FILE] [-O] [-w] PROGRAM\n"
                            "\n"
                            "Compiles and runs a Mini-C program. PROGRAM is a file, or - for standard input.\n"
                            "\n"
                            "  --emit=tokens  print the tokens instead of running the program\n"
                            "  --emit=rules   print the grammar rules in the order of their reduction\n"
                            "  --emit=ast     print the syntax tree\n"
                            "  --emit=ucode   print the generated code\n"
                            "  --trace        run the program, and print every instruction to standard error\n"
                            "  -o FILE        write the output to FILE\n"
                            "  -O             optimize the generated code\n"
                            "  -w             do not print warnings\n"
                            "\n"
                            "exit status: 0 success, 1 error in the program, 2 wrong usage or a file problem,\n"
                            "             3 error while running the program\n";

/* Returns false if the command line is invalid. */
static bool parse_options(int argc, char **argv, Options *options)
{
    *options = (Options){.action = RUN};
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        bool found = false;
        for (size_t k = 0; k < sizeof emit_options / sizeof *emit_options; k++) {
            if (strcmp(arg, emit_options[k].option) == 0) {
                options->action = emit_options[k].action;
                found = true;
            }
        }
        if (found)
            continue;
        if (strcmp(arg, "-o") == 0 && i + 1 < argc && !options->output)
            options->output = argv[++i];
        else if (strcmp(arg, "-w") == 0)
            options->hides_warnings = true;
        else if (strcmp(arg, "-O") == 0)
            options->optimizes = true;
        else if (strcmp(arg, "--trace") == 0)
            options->traces = true;
        else if ((arg[0] != '-' || strcmp(arg, "-") == 0) && !options->input)
            options->input = arg;
        else
            return false;
    }
    return options->input != NULL && !(options->traces && options->action != RUN);
}

/* Reads a whole file, and stores which one it was. Returns NULL and sets errno
 * on failure. */
static char *read_file(const char *name, size_t *length, struct stat *identity)
{
    bool is_stdin = strcmp(name, "-") == 0;
    FILE *file = is_stdin ? stdin : fopen(name, "rb");
    if (!file)
        return NULL;
    if (fstat(fileno(file), identity) != 0)
        *identity = (struct stat){0};
    char *text = NULL;
    size_t capacity = 0;
    *length = 0;
    do {
        if (*length == capacity) {
            capacity = capacity ? 2 * capacity : 4096;
            text = xrealloc(text, capacity);
        }
        *length += fread(text + *length, 1, capacity - *length, file);
    } while (!feof(file) && !ferror(file));

    int error = ferror(file) ? errno : 0;
    if (!is_stdin)
        fclose(file);
    if (error) {
        free(text);
        errno = error;
        return NULL;
    }
    return text;
}

static void print_tokens(FILE *out, Scanner *scanner)
{
    Token token;
    do {
        token = scan(scanner);
        fprintf(out, "%d:%d\t%s\n", token.pos.line, token.pos.column, describe_token(scanner->arena, &token));
    } while (token.kind != TOK_END);
}

/* Tells whether a name stands for the file that was the input. Devices such as
 * a terminal can be both. */
static bool is_input(const char *name, const struct stat *input)
{
    struct stat output;
    return stat(name, &output) == 0 && S_ISREG(output.st_mode) && output.st_dev == input->st_dev &&
           output.st_ino == input->st_ino;
}

static int fail(const char *name, const char *reason)
{
    fprintf(stderr, "minic: %s: %s\n", name, reason);
    return EXIT_USAGE;
}

/* Opens the output, which empties an existing file. This happens only when there
 * is something to write: a program with errors leaves the file as it was. */
static FILE *open_output(const Options *options)
{
    FILE *out = options->output ? fopen(options->output, "w") : stdout;
    if (!out)
        fail(options->output, strerror(errno));
    return out;
}

/* Closes the output and returns the exit status. Without the check, a full disk
 * would go unnoticed. */
static int close_output(const Options *options, FILE *out, int status)
{
    bool failed = ferror(out) != 0;
    failed |= fclose(out) != 0;
    return failed ? fail(options->output ? options->output : "standard output", strerror(errno)) : status;
}

/* Prints what the first stages do while they are working. */
static int emit_progress(const Options *options, Scanner *scanner)
{
    Diag *diag = scanner->diag;
    if (options->output) {
        /* Look for errors first, on a copy, because they show up only on the way. */
        Scanner copy = *scanner;
        if (options->action == EMIT_RULES)
            parse(&copy, NULL);
        else
            while (scan(&copy).kind != TOK_END)
                ;
        if (diag->errors)
            return EXIT_COMPILE_ERROR;
    }
    FILE *out = open_output(options);
    if (!out)
        return EXIT_USAGE;
    if (options->action == EMIT_RULES)
        parse(scanner, out);
    else
        print_tokens(out, scanner);
    return close_output(options, out, diag->errors ? EXIT_COMPILE_ERROR : EXIT_OK);
}

/* Prints the tree or the code, or runs the program. */
static int emit_result(const Options *options, Scanner *scanner)
{
    Diag *diag = scanner->diag;
    ProgramInfo info;
    Node *tree = parse(scanner, NULL);
    if (!tree || (options->action != EMIT_AST && !check_program(tree, diag, scanner->arena, &info)))
        return EXIT_COMPILE_ERROR;
    FILE *out = open_output(options);
    if (!out)
        return EXIT_USAGE;
    if (options->action == EMIT_AST) {
        print_tree(out, tree);
        return close_output(options, out, EXIT_OK);
    }

    int status = EXIT_OK;
    Program program = generate_code(tree, &info);
    if (options->optimizes)
        optimize(&program);
    if (options->action == EMIT_UCODE)
        print_program(out, &program);
    else if (run_program(&program, &(RunOptions){.in = stdin,
                                                 .out = out,
                                                 .errors = stderr,
                                                 .trace = options->traces ? stderr : NULL,
                                                 .source = diag->source}) == RUN_FAILED)
        status = EXIT_RUNTIME_ERROR;
    program_free(&program);
    return close_output(options, out, status);
}

int main(int argc, char **argv)
{
    if (argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        fputs(usage, stdout);
        return EXIT_OK;
    }
    Options options;
    if (!parse_options(argc, argv, &options)) {
        fputs(usage, stderr);
        return EXIT_USAGE;
    }

    size_t length;
    struct stat input;
    char *text = read_file(options.input, &length, &input);
    if (!text)
        return fail(options.input, strerror(errno));
    if (options.output && is_input(options.output, &input)) {
        free(text);
        return fail(options.output, "is both the input and the output");
    }

    Arena arena = {0};
    const char *name = strcmp(options.input, "-") == 0 ? "<stdin>" : options.input;
    Diag diag = {.source = {.file = name, .text = text, .length = length},
                 .out = stderr,
                 .hides_warnings = options.hides_warnings};
    Scanner scanner;
    scanner_init(&scanner, &diag, &arena);
    bool prints_progress = options.action == EMIT_TOKENS || options.action == EMIT_RULES;
    int status = prints_progress ? emit_progress(&options, &scanner) : emit_result(&options, &scanner);
    arena_free(&arena);
    free(text);
    return status;
}
