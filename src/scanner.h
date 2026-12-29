/* The scanner turns source text into tokens. */
#ifndef SCANNER_H
#define SCANNER_H

#include <stdbool.h>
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

/* Starts at the beginning of the source that belongs to diag. */
void scanner_init(Scanner *s, Diag *diag, Arena *arena);

/* Returns the next token, and TOK_END at the end of the text and ever after.
 * Errors are reported, and scanning continues behind them. */
Token scan(Scanner *s);

/* Tells whether a name is a keyword of C that Mini-C does not have. In Mini-C it
 * is an identifier like any other. */
bool is_missing_keyword(const char *name);

/* Describes a token for an error message. The result is allocated in the arena. */
const char *describe_token(Arena *arena, const Token *token);

#endif
