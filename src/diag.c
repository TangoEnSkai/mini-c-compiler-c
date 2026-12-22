#include "diag.h"

#include <stdarg.h>

enum { MAX_PRINTED = 20 };

void error_at(Diag *diag, Pos pos, const char *format, ...)
{
    if (++diag->errors > MAX_PRINTED) {
        if (diag->errors == MAX_PRINTED + 1)
            fprintf(diag->out, "%s: too many errors\n", diag->file);
        return;
    }
    va_list args;
    va_start(args, format);
    fprintf(diag->out, "%s:%d:%d: error: ", diag->file, pos.line, pos.column);
    vfprintf(diag->out, format, args);
    fputc('\n', diag->out);
    va_end(args);
}
