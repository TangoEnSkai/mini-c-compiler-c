/* Semantic analysis: finds the meaning of every name and checks the rules of
 * the language that the grammar cannot express. */
#ifndef SEMA_H
#define SEMA_H

#include <stdbool.h>

#include "ast.h"
#include "diag.h"
#include "util.h"

typedef enum { TYPE_VOID, TYPE_INT, TYPE_ARRAY, TYPE_ERROR } Type;

typedef enum {
    SYMBOL_VARIABLE,
    SYMBOL_CONSTANT,
    SYMBOL_FUNCTION, /* defined in the program */
    SYMBOL_READ,     /* the built-in functions */
    SYMBOL_WRITE,
    SYMBOL_ERROR /* stands for an undeclared name after it was reported */
} SymbolKind;

/* What a name stands for. */
typedef struct Symbol {
    SymbolKind kind;
    Type type; /* of the variable, or of the function's result */
    const char *name;
    Pos pos;       /* of the declaration; line 0 for built-in functions */
    int32_t value; /* SYMBOL_CONSTANT */
    bool is_used;  /* apart from calls of a function by itself */

    /* SYMBOL_VARIABLE. Variables live at an offset in the memory of the program
     * (globals) or of a function call. An array parameter takes two words, the
     * address and the length of the array that was passed. */
    bool is_global, is_parameter;
    int offset;
    int length; /* number of elements of an array that is not a parameter */

    /* Functions. */
    Type *parameters;
    int parameter_count, parameter_words;
    int local_words;
    int number; /* counts the functions of the program, from 0 */

    /* Used by the symbol table. */
    int depth;
    struct Symbol *next_in_bucket, *previous;
} Symbol;

typedef struct {
    int global_words;
    int function_count;
    Symbol *main;
} ProgramInfo;

/* Checks a program and sets Node.symbol of its identifiers. Returns false if
 * there were errors, which are reported. */
bool check_program(Node *program, Diag *diag, Arena *arena, ProgramInfo *info);

#endif
