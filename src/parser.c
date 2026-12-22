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
    Token token; /* the next token */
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
    p->token = scan(p->scanner);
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

static void report_unexpected_token(Parser *p)
{
    enum { MAX_LISTED = 3 };
    const int16_t *actions = parse_action[current_state(p)];
    const char *expected[MAX_LISTED];
    int count = 0;
    for (int kind = 0; kind < TOKEN_COUNT; kind++) {
        if (actions[kind] == 0)
            continue;
        if (count < MAX_LISTED)
            expected[count] = kind == TOK_IDENT    ? "an identifier"
                              : kind == TOK_NUMBER ? "a number"
                                                   : describe_token(p->scanner->arena, &(Token){.kind = (TokenKind)kind});
        count++;
    }

    char hint[128] = "";
    if (count == 1)
        snprintf(hint, sizeof hint, ", expected %s", expected[0]);
    else if (count == 2)
        snprintf(hint, sizeof hint, ", expected %s or %s", expected[0], expected[1]);
    else if (count == 3)
        snprintf(hint, sizeof hint, ", expected %s, %s or %s", expected[0], expected[1], expected[2]);
    error_at(p->scanner->diag, p->token.pos, "unexpected %s%s", describe_token(p->scanner->arena, &p->token), hint);
}

/* Tells whether the parser can resume in a state after an error: in a list of
 * statements, declarations, or functions. */
static bool can_resume(int state)
{
    const int16_t *next = parse_goto[state];
    return (next[NT_STATEMENT] && parse_action[state][TOK_RBRACE]) || next[NT_DECLARATION] || next[NT_EXTERNAL_DCL];
}

/* Recovers from a syntax error: returns to the innermost list and skips the
 * rest of the statement or declaration. Returns false if nothing is left to
 * parse; that the file ends too early is then a consequence of the error. */
static bool recover(Parser *p)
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
        p->token = scan(p->scanner);
        if (kind == TOK_LBRACE)
            braces++;
        else if (kind == TOK_RBRACE && braces > 0)
            braces--;
        bool ends = kind == TOK_SEMICOLON || kind == TOK_RBRACE;
        if (ends && braces == 0 && p->token.kind != TOK_ELSE)
            return p->token.kind != TOK_END;
    }
}

/* Runs the parser. Returns the tree, or NULL if parsing was abandoned. */
static Node *run(Parser *p, FILE *trace)
{
    push(p, (Entry){.state = 0});
    p->token = scan(p->scanner);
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
            report_unexpected_token(p);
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
