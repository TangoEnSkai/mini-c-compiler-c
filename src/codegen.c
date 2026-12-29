#include "codegen.h"

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

/* ---- Instructions and labels ---- */

static void emit(Program *p, Pos pos, Opcode op, int32_t a, int32_t b)
{
    GROW(p->code, p->count, p->capacity);
    p->code[p->count++] = (Instruction){.op = op, .a = a, .b = b, .pos = pos};
}

static void emit_op(Program *p, Pos pos, Opcode op) { emit(p, pos, op, 0, 0); }

/* Emits lod, str or lda for the word at an offset in a variable. */
static void emit_variable(Program *p, const Node *name, Opcode op, int offset)
{
    const Symbol *symbol = name->symbol;
    emit(p, name->pos, op, symbol->is_global ? BLOCK_GLOBAL : BLOCK_LOCAL, symbol->offset + offset);
    p->code[p->count - 1].name = symbol->name;
}

/* A target of jumps. Until its address is known, the jumps to it form a list:
 * each has the number of the previous one as its operand. */
typedef struct {
    int address;   /* or -1 */
    int last_jump; /* or -1 */
} Label;

static const Label new_label = {-1, -1};

static void emit_jump(Program *p, Pos pos, Opcode op, Label *label)
{
    emit(p, pos, op, label->address >= 0 ? label->address : label->last_jump, 0);
    if (label->address < 0)
        label->last_jump = p->count - 1;
}

/* Makes a label stand for the next instruction. */
static void place(Program *p, Label *label)
{
    label->address = p->count;
    for (int jump = label->last_jump; jump >= 0;) {
        int previous = p->code[jump].a;
        p->code[jump].a = label->address;
        jump = previous;
    }
}

/* ---- Expressions ---- */

static void gen_value(Program *p, const Node *node);
static void gen_effect(Program *p, const Node *node);

/* Pushes the address and the length of an array. */
static void gen_array(Program *p, const Node *name)
{
    if (name->symbol->is_parameter) {
        emit_variable(p, name, OP_LOD, 0);
        emit_variable(p, name, OP_LOD, 1);
    } else {
        emit_variable(p, name, OP_LDA, 0);
        emit(p, name->pos, OP_LDC, name->symbol->length, 0);
    }
}

/* Pushes the address of an array element. */
static void gen_element_address(Program *p, const Node *node)
{
    gen_array(p, node->son);
    gen_value(p, node->son->brother);
    emit_op(p, node->pos, OP_IDX);
}

/* Returns the instruction for a binary operator or a compound assignment. */
static Opcode binary_opcode(NodeKind kind)
{
    switch (kind) {
    case NODE_ADD: case NODE_ADD_ASSIGN: return OP_ADD;
    case NODE_SUB: case NODE_SUB_ASSIGN: return OP_SUB;
    case NODE_MUL: case NODE_MUL_ASSIGN: return OP_MULT;
    case NODE_DIV: case NODE_DIV_ASSIGN: return OP_DIV;
    case NODE_MOD: case NODE_MOD_ASSIGN: return OP_MOD;
    case NODE_EQ: return OP_EQ;
    case NODE_NE: return OP_NE;
    case NODE_LT: return OP_LT;
    case NODE_LE: return OP_LE;
    case NODE_GT: return OP_GT;
    default: return OP_GE;
    }
}

/* Generates "target = value" or "target op= value". The operand on the left is
 * evaluated first, and only once. If is_used, the new value is pushed. */
static void gen_assignment(Program *p, const Node *node, bool is_used)
{
    const Node *target = node->son, *value = target->brother;
    bool is_element = target->kind == NODE_INDEX, is_compound = node->kind != NODE_ASSIGN_OP;

    if (is_element)
        gen_element_address(p, target);
    if (is_compound && is_element) {
        emit_op(p, target->pos, OP_DUP);
        emit_op(p, target->pos, OP_LDI);
    } else if (is_compound) {
        emit_variable(p, target, OP_LOD, 0);
    }
    gen_value(p, value);
    if (is_compound)
        emit_op(p, node->pos, binary_opcode(node->kind));

    if (is_element) {
        emit_op(p, node->pos, is_used ? OP_STK : OP_STI);
    } else {
        if (is_used)
            emit_op(p, node->pos, OP_DUP);
        emit_variable(p, target, OP_STR, 0);
    }
}

/* Generates ++ and --. If is_used, the value of the expression is pushed. */
static void gen_step(Program *p, const Node *node, bool is_used)
{
    const Node *target = node->son;
    bool is_post = node->kind == NODE_POST_INC || node->kind == NODE_POST_DEC;
    bool is_inc = node->kind == NODE_PRE_INC || node->kind == NODE_POST_INC;
    Opcode step = is_inc ? OP_INC : OP_DEC, undo = is_inc ? OP_DEC : OP_INC;

    if (target->kind == NODE_INDEX) {
        gen_element_address(p, target);
        emit_op(p, node->pos, OP_DUP);
        emit_op(p, node->pos, OP_LDI);
        emit_op(p, node->pos, step);
        emit_op(p, node->pos, is_used ? OP_STK : OP_STI);
        if (is_used && is_post) /* exact, because arithmetic wraps around */
            emit_op(p, node->pos, undo);
        return;
    }
    emit_variable(p, target, OP_LOD, 0);
    if (is_used && is_post)
        emit_op(p, node->pos, OP_DUP);
    emit_op(p, node->pos, step);
    if (is_used && !is_post)
        emit_op(p, node->pos, OP_DUP);
    emit_variable(p, target, OP_STR, 0);
}

/* Generates a call. The result is pushed, if the function has one. */
static void gen_call(Program *p, const Node *node)
{
    const Node *callee = node->son, *argument = callee->brother ? callee->brother->son : NULL;
    const Symbol *function = callee->symbol;
    for (const Type *type = function->parameters; argument; argument = argument->brother, type++) {
        if (*type == TYPE_ARRAY)
            gen_array(p, argument);
        else
            gen_value(p, argument);
    }
    if (function->kind == SYMBOL_READ)
        emit_op(p, callee->pos, OP_READ);
    else if (function->kind == SYMBOL_WRITE)
        emit_op(p, callee->pos, OP_WRITE);
    else
        emit(p, callee->pos, OP_CALL, function->number, 0);
}

/* Jumps to a label if a condition has the given outcome, and continues with the
 * next instruction otherwise. */
static void gen_jump(Program *p, const Node *node, bool outcome, Label *label)
{
    if (node->kind == NODE_LOGICAL_NOT) {
        gen_jump(p, node->son, !outcome, label);
    } else if (node->kind == NODE_LOGICAL_AND || node->kind == NODE_LOGICAL_OR) {
        const Node *left = node->son, *right = left->brother;
        bool deciding = node->kind == NODE_LOGICAL_OR; /* the outcome of left that makes right irrelevant */
        if (outcome == deciding) {
            gen_jump(p, left, outcome, label);
            gen_jump(p, right, outcome, label);
        } else {
            Label skip = new_label;
            gen_jump(p, left, deciding, &skip);
            gen_jump(p, right, outcome, label);
            place(p, &skip);
        }
    } else {
        gen_value(p, node);
        emit_jump(p, node->pos, outcome ? OP_TJP : OP_FJP, label);
    }
}

/* Pushes the value of an integer expression. */
static void gen_value(Program *p, const Node *node)
{
    switch (node->kind) {
    case NODE_NUMBER:
        emit(p, node->pos, OP_LDC, node->value, 0);
        break;
    case NODE_IDENT:
        if (node->symbol->kind == SYMBOL_CONSTANT)
            emit(p, node->pos, OP_LDC, node->symbol->value, 0);
        else
            emit_variable(p, node, OP_LOD, 0);
        break;
    case NODE_INDEX:
        gen_element_address(p, node);
        emit_op(p, node->pos, OP_LDI);
        break;
    case NODE_CALL:
        gen_call(p, node);
        break;
    case NODE_ASSIGN_OP:
    case NODE_ADD_ASSIGN:
    case NODE_SUB_ASSIGN:
    case NODE_MUL_ASSIGN:
    case NODE_DIV_ASSIGN:
    case NODE_MOD_ASSIGN:
        gen_assignment(p, node, true);
        break;
    case NODE_PRE_INC:
    case NODE_PRE_DEC:
    case NODE_POST_INC:
    case NODE_POST_DEC:
        gen_step(p, node, true);
        break;
    case NODE_UNARY_MINUS:
    case NODE_LOGICAL_NOT:
        gen_value(p, node->son);
        emit_op(p, node->pos, node->kind == NODE_UNARY_MINUS ? OP_NEG : OP_NOT);
        break;
    case NODE_LOGICAL_AND:
    case NODE_LOGICAL_OR: {
        Label is_false = new_label, end = new_label;
        gen_jump(p, node, false, &is_false);
        emit(p, node->pos, OP_LDC, 1, 0);
        emit_jump(p, node->pos, OP_UJP, &end);
        place(p, &is_false);
        emit(p, node->pos, OP_LDC, 0, 0);
        place(p, &end);
        break;
    }
    default:
        gen_value(p, node->son);
        gen_value(p, node->son->brother);
        emit_op(p, node->pos, binary_opcode(node->kind));
        break;
    }
}

/* Evaluates an expression of any type whose value is not used. */
static void gen_effect(Program *p, const Node *node)
{
    switch (node->kind) {
    case NODE_IDENT: /* possibly an array */
    case NODE_NUMBER:
        break;
    case NODE_ASSIGN_OP:
    case NODE_ADD_ASSIGN:
    case NODE_SUB_ASSIGN:
    case NODE_MUL_ASSIGN:
    case NODE_DIV_ASSIGN:
    case NODE_MOD_ASSIGN:
        gen_assignment(p, node, false);
        break;
    case NODE_PRE_INC:
    case NODE_PRE_DEC:
    case NODE_POST_INC:
    case NODE_POST_DEC:
        gen_step(p, node, false);
        break;
    case NODE_CALL:
        gen_call(p, node);
        if (node->son->symbol->type != TYPE_VOID)
            emit_op(p, node->pos, OP_POP);
        break;
    default:
        gen_value(p, node);
        emit_op(p, node->pos, OP_POP);
        break;
    }
}

/* ---- Declarations and statements ---- */

/* Stores the initial values of the variables in a declaration. */
static void gen_declaration(Program *p, const Node *declaration)
{
    for (const Node *item = declaration->son->brother; item; item = item->brother) {
        const Node *name = item->son->son, *value = item->son->brother;
        if (name->symbol->kind == SYMBOL_CONSTANT || !value)
            continue;
        emit(p, value->pos, OP_LDC, value->value, 0);
        emit_variable(p, name, OP_STR, 0);
    }
}

static void gen_statement(Program *p, const Node *node)
{
    switch (node->kind) {
    case NODE_COMPOUND_ST:
        for (const Node *d = node->son->son; d; d = d->brother)
            gen_declaration(p, d);
        for (const Node *s = node->son->brother ? node->son->brother->son : NULL; s; s = s->brother)
            gen_statement(p, s);
        break;
    case NODE_EXP_ST:
        if (node->son)
            gen_effect(p, node->son);
        break;
    case NODE_RETURN_ST:
        if (node->son)
            gen_value(p, node->son);
        emit_op(p, node->pos, node->son ? OP_RETV : OP_RET);
        break;
    case NODE_WHILE_ST: {
        Label start = new_label, end = new_label;
        place(p, &start);
        gen_jump(p, node->son, false, &end);
        gen_statement(p, node->son->brother);
        emit_jump(p, node->pos, OP_UJP, &start);
        place(p, &end);
        break;
    }
    default: { /* if, with or without else */
        const Node *then = node->son->brother, *otherwise = then->brother;
        Label is_false = new_label, end = new_label;
        gen_jump(p, node->son, false, &is_false);
        gen_statement(p, then);
        if (otherwise) {
            emit_jump(p, node->pos, OP_UJP, &end);
            place(p, &is_false);
            gen_statement(p, otherwise);
            place(p, &end);
        } else {
            place(p, &is_false);
        }
        break;
    }
    }
}

static void gen_function(Program *p, const Node *definition)
{
    const Node *body = definition->son->brother, *name = definition->son->son->brother;
    const Symbol *function = name->symbol;
    p->functions[function->number] = (Function){
        .name = function->name, .entry = p->count, .has_result = function->type != TYPE_VOID};
    emit(p, name->pos, OP_PROC, function->parameter_words, function->local_words);
    gen_statement(p, body);
    /* The end of the body may be reached without a return statement. */
    if (function->type == TYPE_VOID) {
        emit_op(p, name->pos, OP_RET);
    } else {
        emit(p, name->pos, OP_LDC, 0, 0);
        emit_op(p, name->pos, OP_RETV);
    }
}

Program generate_code(const Node *tree, const ProgramInfo *info)
{
    Program p = {.function_count = info->function_count};
    p.functions = xrealloc(NULL, (size_t)info->function_count * sizeof *p.functions);

    Pos start = info->main->pos;
    emit(&p, start, OP_BGN, info->global_words, 0);
    for (const Node *node = tree->son; node; node = node->brother)
        if (node->kind != NODE_FUNC_DEF)
            gen_declaration(&p, node);
    emit(&p, start, OP_CALL, info->main->number, 0);
    emit_op(&p, start, OP_END);

    for (const Node *node = tree->son; node; node = node->brother)
        if (node->kind == NODE_FUNC_DEF)
            gen_function(&p, node);
    return p;
}
