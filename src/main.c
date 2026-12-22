/* The command line of the Mini-C compiler. */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "diag.h"
#include "parser.h"
#include "scanner.h"
#include "sema.h"
#include "util.h"

enum { EXIT_OK = 0, EXIT_COMPILE_ERROR = 1, EXIT_USAGE = 2 };

typedef enum { EMIT_NOTHING, EMIT_TOKENS, EMIT_RULES, EMIT_AST } Emit;

typedef struct {
    Emit emit;
    const char *input, *output;
} Options;

static const char usage[] = "usage: minic [--emit=tokens|rules|ast] [-o FILE] FILE\n"
                            "\n"
                            "  --emit=tokens  print the tokens\n"
                            "  --emit=rules   print the grammar rules in the order of their reduction\n"
                            "  --emit=ast     print the syntax tree\n"
                            "  -o FILE        write to FILE instead of standard output\n"
                            "\n"
                            "Without --emit, the program is only checked. FILE can be - for standard input.\n";

/* Returns false if the command line is invalid. */
static bool parse_options(int argc, char **argv, Options *options)
{
    *options = (Options){.emit = EMIT_NOTHING};
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--emit=tokens") == 0) {
            options->emit = EMIT_TOKENS;
        } else if (strcmp(arg, "--emit=rules") == 0) {
            options->emit = EMIT_RULES;
        } else if (strcmp(arg, "--emit=ast") == 0) {
            options->emit = EMIT_AST;
        } else if (strcmp(arg, "-o") == 0 && i + 1 < argc && !options->output) {
            options->output = argv[++i];
        } else if ((arg[0] != '-' || strcmp(arg, "-") == 0) && !options->input) {
            options->input = arg;
        } else {
            return false;
        }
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

static int compile(const Options *options, const char *text, size_t length, FILE *out)
{
    Arena arena = {0};
    Diag diag = {.file = strcmp(options->input, "-") == 0 ? "<stdin>" : options->input, .out = stderr};
    Scanner scanner;
    scanner_init(&scanner, text, length, &diag, &arena);

    if (options->emit == EMIT_TOKENS) {
        print_tokens(out, &scanner);
    } else {
        Node *program = parse(&scanner, options->emit == EMIT_RULES ? out : NULL);
        ProgramInfo info;
        if (program && options->emit == EMIT_AST)
            print_tree(out, program);
        else if (program && options->emit == EMIT_NOTHING)
            check_program(program, &diag, &arena, &info);
    }
    arena_free(&arena);
    return diag.errors ? EXIT_COMPILE_ERROR : EXIT_OK;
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
