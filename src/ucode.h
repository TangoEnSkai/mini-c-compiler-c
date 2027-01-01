/* U-code: the instructions of a small stack machine, described in
 * docs/ucode.md. */
#ifndef UCODE_H
#define UCODE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "diag.h"

/* All instructions with their operands. */
#define INSTRUCTIONS(X)                                                                                                \
    /* program and functions */                                                                                        \
    X(BGN, "bgn", ONE) X(END, "end", NONE) X(PROC, "proc", TWO) X(CALL, "call", FUNCTION)                              \
    X(RET, "ret", NONE) X(RETV, "retv", NONE)                                                                          \
    /* loading and storing */                                                                                          \
    X(LDC, "ldc", ONE) X(LOD, "lod", TWO) X(STR, "str", TWO) X(LDA, "lda", TWO)                                        \
    X(IDX, "idx", NONE) X(LDI, "ldi", NONE) X(STI, "sti", NONE) X(STK, "stk", NONE)                                    \
    X(DUP, "dup", NONE) X(POP, "pop", NONE)                                                                            \
    /* calculating and comparing */                                                                                    \
    X(ADD, "add", NONE) X(SUB, "sub", NONE) X(MULT, "mult", NONE) X(DIV, "div", NONE) X(MOD, "mod", NONE)              \
    X(NEG, "neg", NONE) X(INC, "inc", NONE) X(DEC, "dec", NONE) X(NOT, "not", NONE)                                    \
    X(EQ, "eq", NONE) X(NE, "ne", NONE) X(LT, "lt", NONE) X(LE, "le", NONE) X(GT, "gt", NONE) X(GE, "ge", NONE)        \
    /* jumping */                                                                                                      \
    X(UJP, "ujp", LABEL) X(TJP, "tjp", LABEL) X(FJP, "fjp", LABEL)                                                     \
    /* input and output */                                                                                             \
    X(READ, "read", NONE) X(WRITE, "write", NONE)

typedef enum {
#define X(op, name, operands) OP_##op,
    INSTRUCTIONS(X)
#undef X
    OPCODE_COUNT
} Opcode;

/* The first operand of lod, str and lda: where the variable lives. */
enum { BLOCK_GLOBAL = 1, BLOCK_LOCAL = 2 };

typedef struct {
    Opcode op;
    int32_t a, b;     /* operands; jumps have the number of an instruction, calls that of a function */
    Pos pos;          /* in the source, for runtime errors */
    const char *name; /* of the variable, or NULL; only for printing */
} Instruction;

typedef struct {
    const char *name;
    int entry; /* number of its first instruction */
    bool has_result;
} Function;

typedef struct {
    Instruction *code;
    int count, capacity;
    Function *functions;
    int function_count;
} Program;

/* Returns an array with a label number for every instruction that is jumped to,
 * and 0 for all others. Labels are numbered from 1 in the order of the code. */
int *number_labels(const Program *program);

/* Prints instruction i without a line break, and returns the number of characters. */
int print_instruction(FILE *out, const Program *program, int i, const int *labels);

void print_program(FILE *out, const Program *program);

void program_free(Program *program);

#endif
