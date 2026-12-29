/* Error messages about the program being compiled. */
#ifndef DIAG_H
#define DIAG_H

#include <stddef.h>
#include <stdio.h>

/* A position in the source text. Both numbers start at 1; columns count bytes. */
typedef struct {
    int line, column;
} Pos;

/* The program being compiled. */
typedef struct {
    const char *file; /* name for messages */
    const char *text;
    size_t length;
} Source;

typedef struct {
    Source source;
    FILE *out;  /* or NULL to only count the errors */
    int errors; /* number of errors reported so far */
} Diag;

#if defined(__GNUC__)
#define PRINTF_LIKE(string, first) __attribute__((format(printf, string, first)))
#else
#define PRINTF_LIKE(string, first)
#endif

/* Prints "file:line:column: kind: message", followed by the line of the source
 * with a mark below the column. */
void print_message(FILE *out, const Source *source, Pos pos, const char *kind, const char *format, ...)
    PRINTF_LIKE(5, 6);

/* Reports an error in the program. After a number of errors, further ones are
 * counted but no longer printed. */
void error_at(Diag *diag, Pos pos, const char *format, ...) PRINTF_LIKE(3, 4);

#endif
