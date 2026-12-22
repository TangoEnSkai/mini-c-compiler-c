/* The scanner turns source text into tokens. */
#ifndef SCANNER_H
#define SCANNER_H

#include <stdint.h>

#include "diag.h"
#include "grammar.h"
#include "util.h"

typedef struct {
    TokenKind kind;
    Pos pos;
    const char *name; /* TOK_IDENT: the identifier, allocated in the arena */
    int32_t value;    /* TOK_NUMBER */
} Token;

typedef struct {
    const char *next, *end; /* the text that is left */
    Pos pos;                /* position of next */
    Diag *diag;
    Arena *arena;
} Scanner;

void scanner_init(Scanner *s, const char *text, size_t length, Diag *diag, Arena *arena);

/* Returns the next token, and TOK_END at the end of the text and ever after.
 * Errors are reported, and scanning continues behind them. */
Token scan(Scanner *s);

/* Describes a token for an error message. The result is allocated in the arena. */
const char *describe_token(Arena *arena, const Token *token);

#endif
