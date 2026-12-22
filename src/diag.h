/* Error messages about the program being compiled. */
#ifndef DIAG_H
#define DIAG_H

#include <stdio.h>

/* A position in the source text. Both numbers start at 1; columns count bytes. */
typedef struct {
    int line, column;
} Pos;

typedef struct {
    const char *file; /* name of the source file */
    FILE *out;
    int errors; /* number of errors reported so far */
} Diag;

#if defined(__GNUC__)
#define PRINTF_LIKE(string, first) __attribute__((format(printf, string, first)))
#else
#define PRINTF_LIKE(string, first)
#endif

/* Reports an error as "file:line:column: error: message". After a number of
 * errors, further ones are counted but no longer printed. */
void error_at(Diag *diag, Pos pos, const char *format, ...) PRINTF_LIKE(3, 4);

#endif
