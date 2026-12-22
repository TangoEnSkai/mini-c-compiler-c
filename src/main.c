/* The command line of the Mini-C compiler. */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "codegen.h"
#include "diag.h"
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
} Options;

static const char usage[] = "usage: minic [--emit=STAGE] [-o FILE] PROGRAM\n"
                            "\n"
                            "Compiles and runs a Mini-C program. PROGRAM is a file, or - for standard input.\n"
                            "\n"
                            "  --emit=tokens  print the tokens instead of running the program\n"
                            "  --emit=rules   print the grammar rules in the order of their reduction\n"
                            "  --emit=ast     print the syntax tree\n"
                            "  --emit=ucode   print the generated code\n"
                            "  -o FILE        write the output to FILE\n"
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
        else if ((arg[0] != '-' || strcmp(arg, "-") == 0) && !options->input)
            options->input = arg;
        else
            return false;
    }
    return options->input != NULL;
}

/* Reads a whole file. Returns NULL and sets errno on failure. */
static char *read_file(const char *name, size_t *length)
{
    bool is_stdin = strcmp(name, "-") == 0;
    FILE *file = is_stdin ? stdin : fopen(name, "rb");
    if (!file)
        return NULL;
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

/* Runs the stages of the compiler up to the requested one. */
static int compile(const Options *options, const char *text, size_t length, FILE *out)
{
    Arena arena = {0};
    Diag diag = {.file = strcmp(options->input, "-") == 0 ? "<stdin>" : options->input, .out = stderr};
    Scanner scanner;
    scanner_init(&scanner, text, length, &diag, &arena);
    bool run_failed = false;

    if (options->action == EMIT_TOKENS) {
        print_tokens(out, &scanner);
    } else {
        Node *tree = parse(&scanner, options->action == EMIT_RULES ? out : NULL);
        ProgramInfo info;
        if (tree && options->action == EMIT_AST) {
            print_tree(out, tree);
        } else if (tree && options->action != EMIT_RULES && check_program(tree, &diag, &arena, &info)) {
            Program program = generate_code(tree, &info);
            if (options->action == EMIT_UCODE)
                print_program(out, &program);
            else
                run_failed = run_program(&program, &(RunOptions){.in = stdin, .out = out, .errors = stderr,
                                                                 .file = diag.file}) != RUN_FINISHED;
            program_free(&program);
        }
    }
    arena_free(&arena);
    return diag.errors ? EXIT_COMPILE_ERROR : run_failed ? EXIT_RUNTIME_ERROR : EXIT_OK;
}

static int fail(const char *name)
{
    fprintf(stderr, "minic: %s: %s\n", name, strerror(errno));
    return EXIT_USAGE;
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
    char *text = read_file(options.input, &length);
    if (!text)
        return fail(options.input);

    FILE *out = options.output ? fopen(options.output, "w") : stdout;
    if (!out) {
        free(text);
        return fail(options.output);
    }
    int status = compile(&options, text, length, out);
    free(text);

    /* Without this check, a full disk would go unnoticed. */
    bool failed = ferror(out) != 0;
    failed |= fclose(out) != 0;
    if (failed)
        return fail(options.output ? options.output : "standard output");
    return status;
}
