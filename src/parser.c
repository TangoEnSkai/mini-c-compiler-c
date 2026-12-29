#include "parser.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* The later stages walk the tree recursively, so its depth has to be limited. */
enum { MAX_TREE_DEPTH = 1000 };

/* An entry of the parsing stack: a state, and what is known about the symbol
 * that led to it. */
typedef struct {
    int state;
    Pos pos;
    Node *first, *last; /* the nodes of the symbol, linked as brothers */
    int depth;          /* of the deepest of these nodes */
} Entry;

typedef struct {
    Scanner *scanner;
    Token token;   /* the next token */
    Pos token_end; /* the position behind it */
    Token previous;
    Pos previous_end;

    /* Tokens that the program lacks can be inserted before one that was already
     * read. They come from here before scanning goes on. */
    TokenKind inserted;
    int inserted_count;
    Token held;
    bool has_held;

    Entry *stack;
    int count, capacity;
} Parser;

static void push(Parser *p, Entry entry)
{
    GROW(p->stack, p->count, p->capacity);
    p->stack[p->count++] = entry;
}

static int current_state(const Parser *p) { return p->stack[p->count - 1].state; }

static Node *new_node(Parser *p, NodeKind kind, Pos pos)
{
    Node *node = arena_alloc(p->scanner->arena, sizeof *node);
    node->kind = kind;
    node->pos = pos;
    return node;
}

static void next_token(Parser *p)
{
    p->previous = p->token;
    p->previous_end = p->token_end;
    if (p->inserted_count > 0) {
        p->inserted_count--;
        p->token = (Token){.kind = p->inserted, .pos = p->held.pos};
    } else if (p->has_held) {
        p->has_held = false;
        p->token = p->held;
    } else {
        p->token = scan(p->scanner);
    }
    p->token_end = p->scanner->pos;
}

/* Inserts tokens before the next one. */
static void insert(Parser *p, TokenKind kind, int count)
{
    p->held = p->token;
    p->has_held = true;
    p->inserted = kind;
    p->inserted_count = count - 1;
    p->token = (Token){.kind = kind, .pos = p->held.pos};
}

/* Moves the next token onto the stack. Only identifiers and numbers become
 * nodes; the meaning of all other tokens is contained in the rules. */
static void shift(Parser *p, int state)
{
    const Token *token = &p->token;
    Entry entry = {.state = state, .pos = token->pos};
    if (token->kind == TOK_IDENT || token->kind == TOK_NUMBER) {
        Node *leaf = new_node(p, token->kind == TOK_IDENT ? NODE_IDENT : NODE_NUMBER, token->pos);
        leaf->name = token->name;
        leaf->value = token->value;
        entry.first = entry.last = leaf;
        entry.depth = 1;
    }
    push(p, entry);
    next_token(p);
}

/* Replaces the right side of a rule on the stack by its left side. Returns
 * false if the tree became too deep. */
static bool reduce(Parser *p, const Rule *rule)
{
    Entry result = {.pos = p->token.pos}; /* for an empty right side */
    p->count -= rule->length;
    const Entry *right = p->stack + p->count;
    if (rule->length > 0)
        result.pos = right[0].pos;

    for (int i = 0; i < rule->length; i++) {
        if (!right[i].first)
            continue;
        if (result.last)
            result.last->brother = right[i].first;
        else
            result.first = right[i].first;
        result.last = right[i].last;
        if (right[i].depth > result.depth)
            result.depth = right[i].depth;
    }

    if (rule->lhs == NT_PRIMARY_EXP && rule->length == 3)
        result.first->in_parentheses = true;

    if (rule->node >= 0) {
        /* Errors about "a + b" should point to the operator. It is the second
         * symbol in all rules that start with an operand. */
        bool has_operator = rule->length > 1 && right[0].first && !right[1].first;
        Node *node = new_node(p, (NodeKind)rule->node, has_operator ? right[1].pos : result.pos);
        node->son = result.first;
        result.first = result.last = node;
        if (++result.depth > MAX_TREE_DEPTH) {
            error_at(p->scanner->diag, node->pos, "program is nested too deeply");
            return false;
        }
    }

    result.state = parse_goto[current_state(p)][rule->lhs];
    push(p, result);
    return true;
}

/* Tells whether the parser can resume in a state after an error: in a list of
 * statements, declarations, or functions. */
static bool can_resume(int state)
{
    const int16_t *next = parse_goto[state];
    return (next[NT_STATEMENT] && parse_action[state][TOK_RBRACE]) || next[NT_DECLARATION] || next[NT_EXTERNAL_DCL];
}

/* ---- Syntax errors ---- */

/* Tells whether the parser would accept some tokens now. The parsing table alone
 * does not answer this: it can reduce a few rules before it notices an error. */
static bool accepts(const Parser *p, const TokenKind *kinds, int count)
{
    enum { MAX_ADDED = 64 };
    int kept = p->count, added[MAX_ADDED], added_count = 0; /* the stack: what is left of it, and new states */
    for (int i = 0; i < count;) {
        int state = added_count ? added[added_count - 1] : p->stack[kept - 1].state;
        int action = parse_action[state][kinds[i]];
        if (action == ACTION_ACCEPT)
            return true;
        if (action == 0 || added_count == MAX_ADDED)
            return false;
        if (action > 0) {
            added[added_count++] = action;
            i++;
            continue;
        }
        const Rule *rule = &rules[-action];
        int from_added = rule->length < added_count ? rule->length : added_count;
        added_count -= from_added;
        kept -= rule->length - from_added;
        state = added_count ? added[added_count - 1] : p->stack[kept - 1].state;
        added[added_count++] = parse_goto[state][rule->lhs];
    }
    return true;
}

static bool accepts_token(const Parser *p, TokenKind kind) { return accepts(p, &kind, 1); }

/* Finds a keyword of C in the statement or declaration with the error. The
 * parser took it for an identifier, so the error comes only later. Returns its
 * position in the source and stores its name, or returns line 0. */
static Pos find_missing_keyword(const Parser *p, const char **name)
{
    int start = p->count;
    while (!can_resume(p->stack[start - 1].state))
        start--;
    for (; start < p->count; start++) {
        const Node *node = p->stack[start].first;
        while (node && node->son)
            node = node->son;
        if (node && node->kind == NODE_IDENT && is_missing_keyword(node->name)) {
            *name = node->name;
            return node->pos;
        }
    }
    if (p->token.kind == TOK_IDENT && is_missing_keyword(p->token.name)) {
        *name = p->token.name;
        return p->token.pos;
    }
    return (Pos){0, 0};
}

static bool is_specifier(TokenKind kind) { return kind == TOK_CONST || kind == TOK_INT || kind == TOK_VOID; }

/* Tells whether a function definition starts with the next token. */
static bool at_function(const Parser *p)
{
    Diag silent = {.source = p->scanner->diag->source};
    Scanner ahead = *p->scanner;
    ahead.diag = &silent;
    Token token = p->token;
    if (!is_specifier(token.kind))
        return false;
    while (is_specifier(token.kind))
        token = scan(&ahead);
    return token.kind == TOK_IDENT && scan(&ahead).kind == TOK_LPAREN;
}

/* Tells whether the only mistake is a missing semicolon. That has to be likely,
 * not only possible: "a b;" could also lack an operator. */
static bool lacks_semicolon(const Parser *p)
{
    TokenKind kind = p->token.kind;
    bool starts_something = p->token.pos.line > p->previous.pos.line || kind == TOK_RBRACE || kind == TOK_IF ||
                            kind == TOK_ELSE || kind == TOK_WHILE || kind == TOK_RETURN;
    return starts_something && kind != TOK_END && accepts(p, (TokenKind[]){TOK_SEMICOLON, kind}, 2);
}

/* Returns how many closing braces are missing before a function, or 0. */
static int count_missing_braces(const Parser *p)
{
    enum { MAX_MISSING = 8 };
    TokenKind kinds[MAX_MISSING + 1];
    if (!accepts_token(p, TOK_RBRACE) || !at_function(p))
        return 0;
    for (int count = 1; count <= MAX_MISSING; count++) {
        kinds[count - 1] = TOK_RBRACE;
        kinds[count] = p->token.kind;
        if (accepts(p, kinds, count + 1))
            return count;
    }
    return 0;
}

/* Reports a token that does not fit, with the possible ones if they are few. */
static void report_unexpected_token(Parser *p)
{
    enum { MAX_LISTED = 3 };
    Arena *arena = p->scanner->arena;
    const char *token = describe_token(arena, &p->token);
    const char *expected[MAX_LISTED];
    int count = 0;
    for (int kind = 0; kind < TOKEN_COUNT && count <= MAX_LISTED; kind++) {
        if (!accepts_token(p, (TokenKind)kind))
            continue;
        if (count < MAX_LISTED)
            expected[count] = kind == TOK_IDENT    ? "an identifier"
                              : kind == TOK_NUMBER ? "a number"
                                                   : describe_token(arena, &(Token){.kind = (TokenKind)kind});
        count++;
    }

    char hint[128] = "";
    if (count == 1 && accepts_token(p, TOK_NUMBER) && p->token.kind != TOK_SEMICOLON && p->token.kind != TOK_END)
        snprintf(hint, sizeof hint, "; an initial value has to be a number without a sign");
    else if (accepts_token(p, TOK_RBRACE) && is_specifier(p->token.kind))
        snprintf(hint, sizeof hint, "; the declarations of a block come before its statements");
    else if (accepts_token(p, TOK_RBRACE) && p->token.kind == TOK_END)
        snprintf(hint, sizeof hint, "; a '}' is missing");
    else if (count == 1)
        snprintf(hint, sizeof hint, ", expected %s", expected[0]);
    else if (count == 2)
        snprintf(hint, sizeof hint, ", expected %s or %s", expected[0], expected[1]);
    else if (count == 3)
        snprintf(hint, sizeof hint, ", expected %s, %s or %s", expected[0], expected[1], expected[2]);
    error_at(p->scanner->diag, p->token.pos, "unexpected %s%s", token, hint);
}

/* Skips the rest of a statement or declaration. Returns false if nothing is left
 * to parse; that the file ends too early is then a consequence of the error.
 * Semicolons inside of open parentheses, as in the head of "for", do not end it. */
static bool skip(Parser *p, int parentheses)
{
    while (!can_resume(current_state(p))) /* always true for the initial state */
        p->count--;
    bool in_block = !parse_goto[current_state(p)][NT_EXTERNAL_DCL];

    int braces = 0; /* opened while skipping */
    for (;;) {
        TokenKind kind = p->token.kind;
        if (kind == TOK_END)
            return false;
        if (kind == TOK_RBRACE && braces == 0 && in_block)
            return true; /* the end of the block that contains the error */
        next_token(p);
        if (kind == TOK_LBRACE)
            braces++;
        else if (kind == TOK_RBRACE && braces > 0)
            braces--;
        if (kind == TOK_LBRACE || kind == TOK_RBRACE)
            parentheses = 0;
        else if (parentheses > 0 && (kind == TOK_LPAREN || kind == TOK_RPAREN))
            parentheses += kind == TOK_LPAREN ? 1 : -1;
        bool ends = (kind == TOK_SEMICOLON && parentheses == 0) || kind == TOK_RBRACE;
        if (ends && braces == 0 && p->token.kind != TOK_ELSE) {
            if (kind == TOK_RBRACE && !in_block && p->token.kind == TOK_SEMICOLON)
                next_token(p); /* as after a struct */
            return p->token.kind != TOK_END;
        }
    }
}

/* Reports a syntax error and finds a place to continue. Returns false if there
 * is none. */
static bool recover(Parser *p)
{
    Diag *diag = p->scanner->diag;
    const char *keyword;
    Pos pos = find_missing_keyword(p, &keyword);
    if (pos.line > 0) {
        error_at(diag, pos, "Mini-C has no '%s'", keyword);
        /* What follows is C, so characters that Mini-C does not know are no news. */
        Diag silent = {.source = diag->source};
        p->scanner->diag = &silent;
        bool is_in_head = strcmp(keyword, "for") == 0 && p->previous.kind != TOK_RPAREN;
        bool found = skip(p, is_in_head);
        p->scanner->diag = diag;
        return found;
    }
    if (lacks_semicolon(p)) {
        error_at(diag, p->previous_end, "expected ';' after %s", describe_token(p->scanner->arena, &p->previous));
        insert(p, TOK_SEMICOLON, 1);
        return true;
    }
    int braces = count_missing_braces(p);
    if (braces > 0) {
        error_at(diag, p->token.pos, "expected '}' before the next function");
        insert(p, TOK_RBRACE, braces);
        return true;
    }
    report_unexpected_token(p);
    return skip(p, 0);
}

/* Runs the parser. Returns the tree, or NULL if parsing was abandoned. */
static Node *run(Parser *p, FILE *trace)
{
    push(p, (Entry){.state = 0});
    next_token(p);
    for (;;) {
        int action = parse_action[current_state(p)][p->token.kind];
        if (action == ACTION_ACCEPT) {
            return p->stack[p->count - 1].first;
        } else if (action > 0) {
            shift(p, action);
        } else if (action < 0) {
            if (trace)
                fprintf(trace, "%2d  %s\n", -action, rules[-action].text);
            if (!reduce(p, &rules[-action]))
                return NULL;
        } else {
            if (!recover(p))
                return NULL;
        }
    }
}

Node *parse(Scanner *scanner, FILE *trace)
{
    int errors = scanner->diag->errors;
    Parser p = {.scanner = scanner};
    Node *root = run(&p, trace);
    free(p.stack);
    return scanner->diag->errors == errors ? root : NULL;
}
