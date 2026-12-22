/* Generated from grammar/minic.gr by tools/gentable.py. Do not edit. */

#ifndef GRAMMAR_H
#define GRAMMAR_H

#include <stdint.h>

typedef enum {
    TOK_NOT,
    TOK_NE,
    TOK_MOD,
    TOK_MOD_ASSIGN,
    TOK_IDENT,
    TOK_NUMBER,
    TOK_AND,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_MUL,
    TOK_MUL_ASSIGN,
    TOK_PLUS,
    TOK_INC,
    TOK_ADD_ASSIGN,
    TOK_COMMA,
    TOK_MINUS,
    TOK_DEC,
    TOK_SUB_ASSIGN,
    TOK_DIV,
    TOK_DIV_ASSIGN,
    TOK_SEMICOLON,
    TOK_LT,
    TOK_LE,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_GT,
    TOK_GE,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_END,
    TOK_CONST,
    TOK_ELSE,
    TOK_IF,
    TOK_INT,
    TOK_RETURN,
    TOK_VOID,
    TOK_WHILE,
    TOK_LBRACE,
    TOK_OR,
    TOK_RBRACE,
    TOKEN_COUNT
} TokenKind;

typedef enum {
    NT_ACTUAL_PARAM,
    NT_ACTUAL_PARAM_LIST,
    NT_ADDITIVE_EXP,
    NT_ASSIGNMENT_EXP,
    NT_COMPOUND_ST,
    NT_DCL_SPEC,
    NT_DCL_SPECIFIER,
    NT_DCL_SPECIFIERS,
    NT_DECLARATION,
    NT_DECLARATION_LIST,
    NT_DECLARATOR,
    NT_EQUALITY_EXP,
    NT_EXPRESSION,
    NT_EXPRESSION_ST,
    NT_EXTERNAL_DCL,
    NT_FORMAL_PARAM,
    NT_FORMAL_PARAM_LIST,
    NT_FUNCTION_DEF,
    NT_FUNCTION_HEADER,
    NT_FUNCTION_NAME,
    NT_IF_ST,
    NT_INIT_DCL_LIST,
    NT_INIT_DECLARATOR,
    NT_LOGICAL_AND_EXP,
    NT_LOGICAL_OR_EXP,
    NT_MINI_C,
    NT_MULTIPLICATIVE_EXP,
    NT_OPT_ACTUAL_PARAM,
    NT_OPT_DCL_LIST,
    NT_OPT_EXPRESSION,
    NT_OPT_FORMAL_PARAM,
    NT_OPT_NUMBER,
    NT_OPT_STAT_LIST,
    NT_PARAM_DCL,
    NT_POSTFIX_EXP,
    NT_PRIMARY_EXP,
    NT_RELATIONAL_EXP,
    NT_RETURN_ST,
    NT_STATEMENT,
    NT_STATEMENT_LIST,
    NT_TRANSLATION_UNIT,
    NT_TYPE_QUALIFIER,
    NT_TYPE_SPECIFIER,
    NT_UNARY_EXP,
    NT_WHILE_ST,
    NONTERMINAL_COUNT
} Nonterminal;

typedef enum {
    NODE_IDENT,
    NODE_NUMBER,
    NODE_PROGRAM,
    NODE_FUNC_DEF,
    NODE_FUNC_HEAD,
    NODE_DCL_SPEC,
    NODE_CONST_NODE,
    NODE_INT_NODE,
    NODE_VOID_NODE,
    NODE_FORMAL_PARA,
    NODE_PARAM_DCL,
    NODE_COMPOUND_ST,
    NODE_DCL_LIST,
    NODE_DCL,
    NODE_DCL_ITEM,
    NODE_SIMPLE_VAR,
    NODE_ARRAY_VAR,
    NODE_STAT_LIST,
    NODE_EXP_ST,
    NODE_IF_ST,
    NODE_IF_ELSE_ST,
    NODE_WHILE_ST,
    NODE_RETURN_ST,
    NODE_ASSIGN_OP,
    NODE_ADD_ASSIGN,
    NODE_SUB_ASSIGN,
    NODE_MUL_ASSIGN,
    NODE_DIV_ASSIGN,
    NODE_MOD_ASSIGN,
    NODE_LOGICAL_OR,
    NODE_LOGICAL_AND,
    NODE_EQ,
    NODE_NE,
    NODE_GT,
    NODE_LT,
    NODE_GE,
    NODE_LE,
    NODE_ADD,
    NODE_SUB,
    NODE_MUL,
    NODE_DIV,
    NODE_MOD,
    NODE_UNARY_MINUS,
    NODE_LOGICAL_NOT,
    NODE_PRE_INC,
    NODE_PRE_DEC,
    NODE_INDEX,
    NODE_CALL,
    NODE_POST_INC,
    NODE_POST_DEC,
    NODE_ACTUAL_PARAM,
    NODE_KIND_COUNT
} NodeKind;

enum { RULE_COUNT = 98, STATE_COUNT = 152 };

/* A grammar rule. node is the NodeKind to build, or -1. */
typedef struct {
    int16_t lhs, length, node;
    const char *text;
} Rule;

/* parse_action holds, per state and token: a state to shift to, if positive; the
 * negated number of a rule to reduce by, if negative; ACTION_ACCEPT; or 0 for an
 * error. parse_goto holds the next state per nonterminal, or 0. State 0 is the
 * initial state, which is never the target of a transition. */
enum { ACTION_ACCEPT = INT16_MAX };

extern const char *const token_spelling[TOKEN_COUNT];
extern const char *const node_name[NODE_KIND_COUNT];
extern const Rule rules[RULE_COUNT];
extern const int16_t parse_action[STATE_COUNT][TOKEN_COUNT];
extern const int16_t parse_goto[STATE_COUNT][NONTERMINAL_COUNT];

#endif
