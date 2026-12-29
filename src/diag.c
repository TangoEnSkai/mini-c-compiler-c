#include "diag.h"

#include <stdarg.h>
#include <string.h>

enum {
    MAX_PRINTED = 20,
    MAX_WIDTH = 120, /* how much of a long line is shown */
    MAX_BEFORE = 80  /* how much of that comes before the mark */
};

/* Tells whether a byte continues a multibyte character of UTF-8. */
static bool is_continuation(char c) { return ((unsigned char)c & 0xC0) == 0x80; }

/* Prints the line of a position and a mark below the column. */
static void print_line(FILE *out, const Source *source, Pos pos)
{
    const char *start = source->text, *end = source->text + source->length;
    for (int line = 1; line < pos.line && start < end; line++) {
        const char *newline = memchr(start, '\n', (size_t)(end - start));
        start = newline ? newline + 1 : end;
    }
    const char *newline = start < end ? memchr(start, '\n', (size_t)(end - start)) : NULL;
    if (newline)
        end = newline;
    if (end > start && end[-1] == '\r')
        end--;
    if (start == end)
        return;

    /* Cut long lines, but not inside of a character. */
    ptrdiff_t before = pos.column - 1 < end - start ? pos.column - 1 : end - start;
    const char *mark = start + before;
    if (before > MAX_BEFORE)
        start = mark - MAX_BEFORE;
    while (start < mark && is_continuation(*start))
        start++;
    if (end - start > MAX_WIDTH)
        end = start + MAX_WIDTH;
    while (end > mark && end < source->text + source->length && is_continuation(*end))
        end--;

    fprintf(out, "%5d | ", pos.line);
    for (const char *c = start; c < end; c++) /* no control characters for the terminal */
        fputc((0 <= *c && *c < ' ' && *c != '\t') || *c == 0x7f ? '?' : *c, out);
    fputs("\n      | ", out);
    for (const char *c = start; c < mark; c++)
        if (!is_continuation(*c))
            fputc(*c == '\t' ? '\t' : ' ', out);
    fputs("^\n", out);
}

static void print_message_list(FILE *out, const Source *source, Pos pos, const char *kind, const char *format,
                               va_list args)
{
    fprintf(out, "%s:%d:%d: %s: ", source->file, pos.line, pos.column, kind);
    vfprintf(out, format, args);
    fputc('\n', out);
    print_line(out, source, pos);
}

void print_message(FILE *out, const Source *source, Pos pos, const char *kind, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    print_message_list(out, source, pos, kind, format, args);
    va_end(args);
}

/* Prints one of count messages of a kind, unless there were too many. */
static void report(const Diag *diag, int count, Pos pos, const char *kind, const char *format, va_list args)
{
    if (!diag->out)
        return;
    if (count <= MAX_PRINTED)
        print_message_list(diag->out, &diag->source, pos, kind, format, args);
    else if (count == MAX_PRINTED + 1)
        fprintf(diag->out, "%s: too many %ss\n", diag->source.file, kind);
}

void error_at(Diag *diag, Pos pos, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    report(diag, ++diag->errors, pos, "error", format, args);
    va_end(args);
}

void warning_at(Diag *diag, Pos pos, const char *format, ...)
{
    if (diag->hides_warnings || diag->errors)
        return;
    va_list args;
    va_start(args, format);
    report(diag, ++diag->warnings, pos, "warning", format, args);
    va_end(args);
}
