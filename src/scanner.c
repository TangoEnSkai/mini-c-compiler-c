#include "scanner.h"

#include <stdio.h>
#include <string.h>

void scanner_init(Scanner *s, Diag *diag, Arena *arena)
{
    const char *text = diag->source.text;
    *s = (Scanner){.next = text, .end = text + diag->source.length, .pos = {1, 1}, .diag = diag, .arena = arena};
}

/* Returns the character at the given distance as an unsigned char, or -1 at the
 * end of the text. NUL is a character like any other. */
static int peek(const Scanner *s, ptrdiff_t distance)
{
    return s->end - s->next > distance ? (unsigned char)s->next[distance] : -1;
}

static void advance(Scanner *s)
{
    if (*s->next++ == '\n') {
        s->pos.line++;
        s->pos.column = 1;
    } else {
        s->pos.column++;
    }
}

/* These do not depend on the locale, unlike the functions in ctype.h. */
static bool is_digit(int c) { return '0' <= c && c <= '9'; }
static bool is_letter(int c) { return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == '_'; }
static bool is_space(int c) { return c == ' ' || ('\t' <= c && c <= '\r'); }

static int digit_value(int c)
{
    if (is_digit(c))
        return c - '0';
    if ('a' <= c && c <= 'f')
        return c - 'a' + 10;
    if ('A' <= c && c <= 'F')
        return c - 'A' + 10;
    return 99; /* not a digit in any base */
}

static void skip_space_and_comments(Scanner *s)
{
    for (;;) {
        if (is_space(peek(s, 0))) {
            advance(s);
        } else if (peek(s, 0) == '/' && peek(s, 1) == '/') {
            while (peek(s, 0) != -1 && peek(s, 0) != '\n')
                advance(s);
        } else if (peek(s, 0) == '/' && peek(s, 1) == '*') {
            Pos start = s->pos;
            advance(s);
            advance(s);
            while (peek(s, 0) != -1 && !(peek(s, 0) == '*' && peek(s, 1) == '/'))
                advance(s);
            if (peek(s, 0) == -1) {
                error_at(s->diag, start, "comment is not terminated");
                return;
            }
            advance(s);
            advance(s);
        } else {
            return;
        }
    }
}

/* Converts a decimal, octal (0...) or hexadecimal (0x...) constant. */
static int32_t convert_number(Scanner *s, Pos pos, const char *text, int length)
{
    int base = 10, i = 0;
    if (length > 1 && text[0] == '0') {
        bool hex = text[1] == 'x' || text[1] == 'X';
        base = hex ? 16 : 8;
        i = hex ? 2 : 1;
    }
    bool valid = i < length;
    int64_t value = 0;
    for (; valid && i < length; i++) {
        int digit = digit_value((unsigned char)text[i]);
        valid = digit < base;
        if (value <= INT32_MAX)
            value = value * base + digit;
    }
    if (!valid)
        error_at(s->diag, pos, "invalid number '%.*s'", length, text);
    else if (value > INT32_MAX)
        error_at(s->diag, pos, "number %.*s is too large", length, text);
    else
        return (int32_t)value;
    return 0;
}

/* Reads an identifier, a keyword or a number. */
static Token scan_word(Scanner *s)
{
    Token token = {.pos = s->pos};
    const char *start = s->next;
    while (is_letter(peek(s, 0)) || is_digit(peek(s, 0)))
        advance(s);
    size_t length = (size_t)(s->next - start);

    if (is_digit(*start)) {
        token.kind = TOK_NUMBER;
        token.value = convert_number(s, token.pos, start, length > 1000 ? 1000 : (int)length);
        return token;
    }
    token.name = arena_string(s->arena, start, length);
    token.kind = TOK_IDENT;
    for (int kind = 0; kind < TOKEN_COUNT; kind++) {
        if (is_letter((unsigned char)token_spelling[kind][0]) && kind != TOK_IDENT && kind != TOK_NUMBER &&
            kind != TOK_END && strcmp(token.name, token_spelling[kind]) == 0)
            token.kind = (TokenKind)kind;
    }
    return token;
}

/* Finds the longest operator or punctuation mark at the current position.
 * Returns its length, or 0 if there is none. */
static size_t match_operator(const Scanner *s, TokenKind *kind)
{
    size_t left = (size_t)(s->end - s->next), best = 0;
    for (int k = 0; k < TOKEN_COUNT; k++) {
        const char *spelling = token_spelling[k];
        size_t length = strlen(spelling);
        if (!is_letter((unsigned char)spelling[0]) && length > best && length <= left &&
            memcmp(s->next, spelling, length) == 0) {
            best = length;
            *kind = (TokenKind)k;
        }
    }
    return best;
}

static void report_invalid_character(Scanner *s)
{
    int c = peek(s, 0);
    if (c == '#') {
        error_at(s->diag, s->pos, "Mini-C has no preprocessor");
        while (peek(s, 1) != -1 && peek(s, 1) != '\n')
            advance(s);
    } else if (c == '&' || c == '|') {
        error_at(s->diag, s->pos, "invalid character '%c'; did you mean '%c%c'?", c, c, c);
    } else if (0x20 < c && c < 0x7f) {
        error_at(s->diag, s->pos, "invalid character '%c'", c);
    } else {
        error_at(s->diag, s->pos, "invalid character with code 0x%02x", (unsigned)c);
        /* The other bytes of a multibyte character are not worth an error each. */
        while (peek(s, 0) >= 0x80 && peek(s, 1) >= 0x80)
            advance(s);
    }
    advance(s);
}

Token scan(Scanner *s)
{
    for (;;) {
        skip_space_and_comments(s);
        Token token = {.pos = s->pos, .kind = TOK_END};
        int c = peek(s, 0);
        if (c == -1)
            return token;
        if (is_letter(c) || is_digit(c))
            return scan_word(s);
        size_t length = match_operator(s, &token.kind);
        if (length > 0) {
            while (length-- > 0)
                advance(s);
            return token;
        }
        report_invalid_character(s);
    }
}

bool is_missing_keyword(const char *name)
{
    static const char *const keywords[] = {
        "auto",   "break",  "case",     "char",   "continue", "default", "do",     "double",  "enum",
        "extern", "float",  "for",      "goto",   "inline",   "long",    "register", "restrict", "short",
        "signed", "sizeof", "static",   "struct", "switch",   "typedef", "union",  "unsigned", "volatile",
    };
    for (size_t i = 0; i < sizeof keywords / sizeof *keywords; i++)
        if (strcmp(name, keywords[i]) == 0)
            return true;
    return false;
}

const char *describe_token(Arena *arena, const Token *token)
{
    const char *format = "'%s'", *text = token_spelling[token->kind];
    char number[16];
    if (token->kind == TOK_END)
        return "end of file";
    if (token->kind == TOK_IDENT) {
        text = token->name;
    } else if (token->kind == TOK_NUMBER) {
        snprintf(number, sizeof number, "%d", (int)token->value);
        text = number;
    }
    size_t size = strlen(text) + 3;
    char *result = arena_alloc(arena, size);
    snprintf(result, size, format, text);
    return result;
}
