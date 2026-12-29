#include "sema.h"

#include <stdlib.h>
#include <string.h>

#include "scanner.h"

enum {
    BUCKETS = 4096,
    MAX_WORDS = 1000000 /* of all global variables, and of the variables of one function */
};

typedef struct {
    Diag *diag;
    Arena *arena;
    ProgramInfo *info;

    /* The symbol table: a hash table of all visible symbols. Inner declarations
     * come first in their bucket, so they hide outer ones. */
    Symbol **buckets;
    Symbol *latest; /* the last declared symbol; linked by previous */
    int depth;      /* 0 for built-in functions, 1 for globals, 2 and up inside functions */

    Symbol *function; /* the function being checked, or NULL */
} Checker;

/* ---- Symbol table ---- */

static Symbol **bucket_of(Checker *c, const char *name)
{
    uint32_t hash = 2166136261u; /* FNV-1a */
    for (; *name; name++)
        hash = (hash ^ (unsigned char)*name) * 16777619u;
    return &c->buckets[hash % BUCKETS];
}

static Symbol *lookup(Checker *c, const char *name)
{
    Symbol *symbol = *bucket_of(c, name);
    while (symbol && strcmp(symbol->name, name) != 0)
        symbol = symbol->next_in_bucket;
    return symbol;
}

/* Declares a name in the current scope. The symbol is usable even if the name
 * was already declared there, which is reported. */
static Symbol *declare(Checker *c, SymbolKind kind, Type type, const char *name, Pos pos)
{
    Symbol *existing = lookup(c, name);
    if (existing && existing->depth == c->depth && existing->kind != SYMBOL_ERROR)
        error_at(c->diag, pos, "'%s' is already declared in line %d", name, existing->pos.line);

    Symbol *symbol = arena_alloc(c->arena, sizeof *symbol);
    *symbol = (Symbol){.kind = kind, .type = type, .name = name, .pos = pos, .depth = c->depth};
    Symbol **bucket = bucket_of(c, name);
    symbol->next_in_bucket = *bucket;
    *bucket = symbol;
    symbol->previous = c->latest;
    c->latest = symbol;
    return symbol;
}

static void open_scope(Checker *c) { c->depth++; }

static void close_scope(Checker *c)
{
    for (; c->latest && c->latest->depth == c->depth; c->latest = c->latest->previous)
        *bucket_of(c, c->latest->name) = c->latest->next_in_bucket;
    c->depth--;
}

/* ---- Expressions ---- */

static Type check_expression(Checker *c, Node *node);

static const char *describe_type(Type type)
{
    return type == TYPE_ARRAY ? "an array" : type == TYPE_VOID ? "a function without a result" : "an integer";
}

/* Checks an expression whose value has to be an integer. */
static void check_integer(Checker *c, Node *node)
{
    Type type = check_expression(c, node);
    if (type != TYPE_INT && type != TYPE_ERROR)
        error_at(c->diag, node->pos, "expected an integer, not %s", describe_type(type));
}

/* Finds the value of an expression that was already checked, if it consists of
 * numbers and constants. Returns false for all others, and if it overflows. */
static bool constant_value(const Node *node, int64_t *value)
{
    int64_t x, y = 0;
    switch (node->kind) {
    case NODE_NUMBER:
        *value = node->value;
        return true;
    case NODE_IDENT:
        *value = node->symbol->value;
        return node->symbol->kind == SYMBOL_CONSTANT;
    case NODE_UNARY_MINUS:
    case NODE_ADD:
    case NODE_SUB:
    case NODE_MUL:
        if (!constant_value(node->son, &x) || (node->son->brother && !constant_value(node->son->brother, &y)))
            return false;
        *value = node->kind == NODE_UNARY_MINUS ? -x : node->kind == NODE_ADD ? x + y : node->kind == NODE_SUB ? x - y : x * y;
        return INT32_MIN <= *value && *value <= INT32_MAX;
    default:
        return false;
    }
}

/* Warns if a division has a divisor that is always 0. */
static void check_divisor(Checker *c, const Node *node)
{
    int64_t divisor;
    if (constant_value(node->son->brother, &divisor) && divisor == 0)
        warning_at(c->diag, node->pos, "division by zero");
}

static Type check_name(Checker *c, Node *node)
{
    node->symbol = lookup(c, node->name);
    if (!node->symbol) {
        error_at(c->diag, node->pos, is_missing_keyword(node->name) ? "Mini-C has no '%s'" : "'%s' is not declared",
                 node->name);
        node->symbol = declare(c, SYMBOL_ERROR, TYPE_ERROR, node->name, node->pos);
    }
    node->symbol->is_used = true;
    switch (node->symbol->kind) {
    case SYMBOL_VARIABLE:
    case SYMBOL_CONSTANT:
    case SYMBOL_ERROR:
        return node->symbol->type;
    default:
        error_at(c->diag, node->pos, "'%s' is a function; call it as %s(...)", node->name, node->name);
        return TYPE_ERROR;
    }
}

static Type check_index(Checker *c, Node *node)
{
    Node *array = node->son, *index = array->brother;
    Type type = check_expression(c, array);
    if (type != TYPE_ARRAY && type != TYPE_ERROR)
        error_at(c->diag, array->pos, "expected an array, not %s", describe_type(type));
    check_integer(c, index);
    if (type != TYPE_ARRAY)
        return TYPE_ERROR;
    int64_t value;
    int length = array->symbol->length;
    if (!array->symbol->is_parameter && constant_value(index, &value) && (value < 0 || value >= length))
        warning_at(c->diag, node->pos, "index %d is outside of the array, which has the length %d", (int)value, length);
    return TYPE_INT;
}

static Type check_call(Checker *c, Node *node)
{
    Node *callee = node->son, *argument = callee->brother ? callee->brother->son : NULL;
    Symbol *function = NULL;
    if (callee->kind != NODE_IDENT) {
        error_at(c->diag, callee->pos, "only functions can be called");
    } else {
        function = lookup(c, callee->name);
        if (!function) {
            error_at(c->diag, callee->pos,
                     is_missing_keyword(callee->name) ? "Mini-C has no '%s'" : "function '%s' is not declared", callee->name);
        } else if (function->kind == SYMBOL_VARIABLE || function->kind == SYMBOL_CONSTANT) {
            error_at(c->diag, callee->pos, "'%s' is not a function", callee->name);
            function = NULL;
        } else if (function->kind == SYMBOL_ERROR) {
            function = NULL;
        }
        callee->symbol = function;
        if (function && function != c->function)
            function->is_used = true;
    }

    int count = 0;
    for (; argument; argument = argument->brother, count++) {
        Type type = check_expression(c, argument);
        if (!function || count >= function->parameter_count)
            continue;
        Type expected = function->parameters[count];
        if (type != expected && type != TYPE_ERROR && expected != TYPE_ERROR)
            error_at(c->diag, argument->pos, "argument %d of '%s' has to be %s, not %s", count + 1, function->name,
                     describe_type(expected), describe_type(type));
    }
    if (!function)
        return TYPE_ERROR;
    if (count != function->parameter_count)
        error_at(c->diag, callee->pos, "'%s' takes %d argument%s, not %d", function->name, function->parameter_count,
                 function->parameter_count == 1 ? "" : "s", count);
    return function->type;
}

/* Checks an operand that is assigned to: a variable or an element of an array. */
static void check_target(Checker *c, Node *node)
{
    int errors = c->diag->errors;
    Type type = check_expression(c, node);
    if (c->diag->errors > errors)
        return;
    if (node->kind == NODE_IDENT && node->symbol->kind == SYMBOL_CONSTANT)
        error_at(c->diag, node->pos, "cannot assign to the constant '%s'", node->name);
    else if (type == TYPE_ARRAY)
        error_at(c->diag, node->pos, "cannot assign to the array '%s'; assign to its elements", node->name);
    else if (node->kind != NODE_IDENT && node->kind != NODE_INDEX)
        error_at(c->diag, node->pos, "cannot assign to this expression");
}

static Type check_expression(Checker *c, Node *node)
{
    switch (node->kind) {
    case NODE_NUMBER:
        return TYPE_INT;
    case NODE_IDENT:
        return check_name(c, node);
    case NODE_INDEX:
        return check_index(c, node);
    case NODE_CALL:
        return check_call(c, node);
    case NODE_ASSIGN_OP:
    case NODE_ADD_ASSIGN:
    case NODE_SUB_ASSIGN:
    case NODE_MUL_ASSIGN:
    case NODE_DIV_ASSIGN:
    case NODE_MOD_ASSIGN:
        check_target(c, node->son);
        check_integer(c, node->son->brother);
        if (node->kind == NODE_DIV_ASSIGN || node->kind == NODE_MOD_ASSIGN)
            check_divisor(c, node);
        return TYPE_INT;
    case NODE_PRE_INC:
    case NODE_PRE_DEC:
    case NODE_POST_INC:
    case NODE_POST_DEC:
        check_target(c, node->son);
        return TYPE_INT;
    default: /* all other operators take and return integers */
        for (Node *operand = node->son; operand; operand = operand->brother)
            check_integer(c, operand);
        if (node->kind == NODE_DIV || node->kind == NODE_MOD)
            check_divisor(c, node);
        return TYPE_INT;
    }
}

/* ---- Declarations ---- */

/* Checks the specifiers of a declaration, as in "const int". Returns the type
 * and stores whether it is constant. */
static Type check_specifiers(Checker *c, const Node *spec, bool *is_const)
{
    const Node *type = NULL, *qualifier = NULL;
    for (const Node *node = spec->son; node; node = node->brother) {
        const Node **slot = node->kind == NODE_CONST_NODE ? &qualifier : &type;
        if (*slot)
            error_at(c->diag, node->pos, "a declaration takes only one %s", slot == &type ? "type" : "'const'");
        *slot = node;
    }
    if (!type)
        error_at(c->diag, spec->pos, "the declaration has no type; add 'int'");
    *is_const = qualifier != NULL;
    return type && type->kind == NODE_VOID_NODE ? TYPE_VOID : TYPE_INT;
}

/* Reserves memory for a variable in one of the two regions. */
static void allocate(Checker *c, Symbol *symbol, int words)
{
    int *used = c->function ? &c->function->local_words : &c->info->global_words;
    int before = c->function ? c->function->parameter_words : 0;
    symbol->is_global = !c->function;
    symbol->offset = before + *used;
    if (words > MAX_WORDS - before - *used)
        error_at(c->diag, symbol->pos, "no memory left for '%s'; %s limited to %d integers", symbol->name,
                 c->function ? "the variables of a function are" : "global variables are", MAX_WORDS);
    else
        *used += words;
}

static void check_declarator(Checker *c, Node *item, Type type, bool is_const)
{
    Node *declarator = item->son, *value = declarator->brother;
    Node *name = declarator->son, *length = name->brother;
    bool is_array = declarator->kind == NODE_ARRAY_VAR;

    if (type == TYPE_VOID)
        error_at(c->diag, name->pos, "the variable '%s' cannot have the type void", name->name);
    if (is_const && is_array)
        error_at(c->diag, name->pos, "the array '%s' cannot be constant", name->name);
    else if (is_const && !value)
        error_at(c->diag, name->pos, "the constant '%s' has no value", name->name);
    else if (is_array && value)
        error_at(c->diag, value->pos, "the array '%s' cannot have an initial value", name->name);
    if (is_array && (!length || length->value == 0))
        error_at(c->diag, name->pos, "the array '%s' has no length", name->name);

    if (is_const && !is_array) {
        name->symbol = declare(c, SYMBOL_CONSTANT, TYPE_INT, name->name, name->pos);
        name->symbol->value = value ? value->value : 0;
        return;
    }
    name->symbol = declare(c, SYMBOL_VARIABLE, is_array ? TYPE_ARRAY : TYPE_INT, name->name, name->pos);
    name->symbol->length = is_array && length ? length->value : 1;
    allocate(c, name->symbol, name->symbol->length);
}

static void check_declaration(Checker *c, Node *declaration)
{
    bool is_const;
    Node *spec = declaration->son;
    Type type = check_specifiers(c, spec, &is_const);
    for (Node *item = spec->brother; item; item = item->brother)
        check_declarator(c, item, type, is_const);
}

/* Warns about a name that is not used. This is known at the end of its scope. */
static void check_use(Checker *c, const Node *name, const char *kind)
{
    if (!name->symbol->is_used)
        warning_at(c->diag, name->pos, "the %s '%s' is never used", kind, name->name);
}

static void check_uses(Checker *c, const Node *declaration)
{
    for (const Node *item = declaration->son->brother; item; item = item->brother) {
        const Node *name = item->son->son;
        check_use(c, name, name->symbol->kind == SYMBOL_CONSTANT ? "constant" : "variable");
    }
}

/* Declares a function, without its parameters and its body. */
static void declare_function(Checker *c, Node *definition)
{
    Node *spec = definition->son->son, *name = spec->brother, *parameters = name->brother;
    bool is_const;
    Type type = check_specifiers(c, spec, &is_const);
    if (is_const)
        error_at(c->diag, spec->pos, "the result of a function cannot be constant");

    Symbol *function = declare(c, SYMBOL_FUNCTION, type, name->name, name->pos);
    name->symbol = function;
    function->number = c->info->function_count++;
    for (Node *p = parameters->son; p; p = p->brother)
        function->parameter_count++;
    function->parameters = arena_alloc(c->arena, (size_t)function->parameter_count * sizeof(Type));
    Type *next = function->parameters;
    for (Node *p = parameters->son; p; p = p->brother)
        *next++ = p->son->brother->kind == NODE_ARRAY_VAR ? TYPE_ARRAY : TYPE_INT;
}

static void declare_parameters(Checker *c, Node *parameters)
{
    for (Node *p = parameters->son; p; p = p->brother) {
        Node *spec = p->son, *declarator = spec->brother, *name = declarator->son;
        bool is_const, is_array = declarator->kind == NODE_ARRAY_VAR;
        if (check_specifiers(c, spec, &is_const) == TYPE_VOID)
            error_at(c->diag, name->pos, "the parameter '%s' cannot have the type void", name->name);
        if (is_const)
            error_at(c->diag, name->pos, "the parameter '%s' cannot be constant", name->name);
        name->symbol = declare(c, SYMBOL_VARIABLE, is_array ? TYPE_ARRAY : TYPE_INT, name->name, name->pos);
        name->symbol->is_parameter = true;
        name->symbol->offset = c->function->parameter_words;
        c->function->parameter_words += is_array ? 2 : 1;
    }
}

/* ---- Statements ---- */

/* The functions for statements return whether the program can continue behind the
 * statement. If they return false, it certainly does not. */
static bool check_statement(Checker *c, Node *node);

/* Returns the position of a statement. That of an expression is its operator. */
static Pos start_of(const Node *statement)
{
    if (statement->kind == NODE_EXP_ST)
        while (statement->son)
            statement = statement->son;
    return statement->pos;
}

static bool is_empty(const Node *statement) { return statement->kind == NODE_EXP_ST && !statement->son; }

/* Checks the contents of a block, whose scope is already open. */
static bool check_block(Checker *c, Node *block)
{
    Node *declarations = block->son, *statements = declarations->brother;
    for (Node *d = declarations->son; d; d = d->brother)
        check_declaration(c, d);
    bool continues = true, was_reported = false;
    for (Node *s = statements ? statements->son : NULL; s; s = s->brother) {
        int errors = c->diag->errors;
        bool statement_continues = check_statement(c, s);
        if (!continues && !was_reported && !is_empty(s) && c->diag->errors == errors) {
            warning_at(c->diag, start_of(s), "this statement is never reached");
            was_reported = true;
        }
        continues = continues && statement_continues;
    }
    for (Node *d = declarations->son; d; d = d->brother)
        check_uses(c, d);
    return continues;
}

/* Checks the condition of an if or while statement. */
static void check_condition(Checker *c, Node *node)
{
    check_integer(c, node);
    if (node->kind == NODE_ASSIGN_OP && !node->in_parentheses)
        warning_at(c->diag, node->pos, "the condition is an assignment; use '==' to compare, or add parentheses");
}

/* Tells whether evaluating an expression can do more than produce a value. */
static bool has_effect(const Node *node)
{
    switch (node->kind) {
    case NODE_CALL:
    case NODE_ASSIGN_OP:
    case NODE_ADD_ASSIGN:
    case NODE_SUB_ASSIGN:
    case NODE_MUL_ASSIGN:
    case NODE_DIV_ASSIGN:
    case NODE_MOD_ASSIGN:
    case NODE_PRE_INC:
    case NODE_PRE_DEC:
    case NODE_POST_INC:
    case NODE_POST_DEC:
        return true;
    default:
        for (const Node *operand = node->son; operand; operand = operand->brother)
            if (has_effect(operand))
                return true;
        return false;
    }
}

/* Tells whether a condition is a constant other than 0. */
static bool is_always_true(const Node *node)
{
    int64_t value;
    return constant_value(node, &value) && value != 0;
}

/* Warns about a semicolon that is the whole body of a statement. */
static void check_body(Checker *c, const Node *body, const char *keyword)
{
    if (is_empty(body))
        warning_at(c->diag, body->pos, "the body of '%s' is empty; remove the ';', or write '{}'", keyword);
}

static void check_return(Checker *c, Node *node)
{
    const Symbol *function = c->function;
    if (node->son && function->type == TYPE_VOID) {
        error_at(c->diag, node->pos, "the function '%s' has no result to return", function->name);
        check_expression(c, node->son);
    } else if (node->son) {
        check_integer(c, node->son);
    } else if (function->type != TYPE_VOID) {
        error_at(c->diag, node->pos, "the function '%s' has to return an integer", function->name);
    }
}

static bool check_statement(Checker *c, Node *node)
{
    bool continues;
    switch (node->kind) {
    case NODE_COMPOUND_ST:
        open_scope(c);
        continues = check_block(c, node);
        close_scope(c);
        return continues;
    case NODE_EXP_ST:
        if (!node->son)
            return true;
        check_expression(c, node->son);
        if (!has_effect(node->son))
            warning_at(c->diag, node->son->pos, "this statement has no effect%s",
                       node->son->kind == NODE_EQ ? "; did you mean '='?" : "");
        return true;
    case NODE_RETURN_ST:
        check_return(c, node);
        return false;
    case NODE_WHILE_ST:
        check_condition(c, node->son);
        if (!has_effect(node->son)) /* the condition can do all the work, as in while (read() > 0); */
            check_body(c, node->son->brother, "while");
        check_statement(c, node->son->brother);
        return !is_always_true(node->son); /* there is no break */
    default: /* if, with or without else */
        check_condition(c, node->son);
        continues = !node->son->brother->brother;
        if (continues)
            check_body(c, node->son->brother, "if");
        else
            check_body(c, node->son->brother->brother, "else");
        for (Node *s = node->son->brother; s; s = s->brother)
            continues |= check_statement(c, s);
        return continues;
    }
}

static void check_function(Checker *c, Node *definition)
{
    Node *head = definition->son, *body = head->brother;
    Node *name = head->son->brother;
    c->function = name->symbol;
    /* Parameters and the outermost variables share a scope. */
    open_scope(c);
    declare_parameters(c, name->brother);
    bool continues = check_block(c, body);
    for (Node *p = name->brother->son; p; p = p->brother)
        check_use(c, p->son->brother->son, "parameter");
    close_scope(c);
    if (continues && c->function->type == TYPE_INT && strcmp(name->name, "main") != 0)
        warning_at(c->diag, name->pos, "'%s' can end without a return statement, which makes its result 0", name->name);
    c->function = NULL;
}

/* ---- Programs ---- */

static void declare_builtin(Checker *c, SymbolKind kind, Type type, const char *name, int parameter_count)
{
    static Type integer[] = {TYPE_INT};
    Symbol *symbol = declare(c, kind, type, name, (Pos){0, 0});
    symbol->parameters = integer;
    symbol->parameter_count = parameter_count;
}

static void check_main(Checker *c)
{
    Symbol *symbol = lookup(c, "main");
    if (!symbol || symbol->kind != SYMBOL_FUNCTION)
        error_at(c->diag, (Pos){1, 1}, "the program has no function 'main'");
    else if (symbol->parameter_count > 0)
        error_at(c->diag, symbol->pos, "'main' cannot have parameters");
    c->info->main = symbol;
}

bool check_program(Node *program, Diag *diag, Arena *arena, ProgramInfo *info)
{
    int errors = diag->errors;
    *info = (ProgramInfo){0};
    Checker c = {.diag = diag, .arena = arena, .info = info};
    c.buckets = arena_alloc(arena, BUCKETS * sizeof *c.buckets);

    declare_builtin(&c, SYMBOL_READ, TYPE_INT, "read", 0);
    declare_builtin(&c, SYMBOL_WRITE, TYPE_VOID, "write", 1);
    open_scope(&c);
    /* All functions first, so that they can call each other in any order. */
    for (Node *node = program->son; node; node = node->brother)
        if (node->kind == NODE_FUNC_DEF)
            declare_function(&c, node);
    for (Node *node = program->son; node; node = node->brother) {
        if (node->kind == NODE_FUNC_DEF)
            check_function(&c, node);
        else
            check_declaration(&c, node);
    }
    check_main(&c);
    for (Node *node = program->son; node; node = node->brother) {
        if (node->kind != NODE_FUNC_DEF)
            check_uses(&c, node);
        else if (node->son->son->brother->symbol != info->main)
            check_use(&c, node->son->son->brother, "function");
    }
    return diag->errors == errors;
}
