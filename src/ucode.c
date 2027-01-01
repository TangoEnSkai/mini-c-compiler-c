#include "ucode.h"

#include <stdlib.h>

#include "util.h"

typedef enum { OPERANDS_NONE, OPERANDS_ONE, OPERANDS_TWO, OPERANDS_LABEL, OPERANDS_FUNCTION } Operands;

static const struct {
    const char *name;
    Operands operands;
} instructions[OPCODE_COUNT] = {
#define X(op, name, operands) {name, OPERANDS_##operands},
    INSTRUCTIONS(X)
#undef X
};

int *number_labels(const Program *program)
{
    int *labels = xrealloc(NULL, (size_t)program->count * sizeof *labels);
    for (int i = 0; i < program->count; i++)
        labels[i] = 0;
    for (int i = 0; i < program->count; i++)
        if (instructions[program->code[i].op].operands == OPERANDS_LABEL)
            labels[program->code[i].a] = 1;
    int count = 0;
    for (int i = 0; i < program->count; i++)
        if (labels[i])
            labels[i] = ++count;
    return labels;
}

int print_instruction(FILE *out, const Program *program, int i, const int *labels)
{
    const Instruction *instruction = &program->code[i];
    const char *name = instructions[instruction->op].name;
    char label[16] = "";
    if (labels[i])
        snprintf(label, sizeof label, "$%d:", labels[i]);
    int start = fprintf(out, "%-8s", label), width;
    switch (instructions[instruction->op].operands) {
    case OPERANDS_ONE:
        width = fprintf(out, "%-5s %d", name, (int)instruction->a);
        break;
    case OPERANDS_TWO:
        width = fprintf(out, "%-5s %d %d", name, (int)instruction->a, (int)instruction->b);
        break;
    case OPERANDS_LABEL:
        width = fprintf(out, "%-5s $%d", name, labels[instruction->a]);
        break;
    case OPERANDS_FUNCTION:
        width = fprintf(out, "%-5s %s", name, program->functions[instruction->a].name);
        break;
    default:
        width = fprintf(out, "%s", name);
        break;
    }
    if (instruction->name)
        width += fprintf(out, "%*s; %s", width < 18 ? 18 - width : 1, "", instruction->name);
    return start + width;
}

void print_program(FILE *out, const Program *program)
{
    int *labels = number_labels(program);
    int function = 0; /* functions are in the order of their code */
    for (int i = 0; i < program->count; i++) {
        if (function < program->function_count && program->functions[function].entry == i)
            fprintf(out, "\n%s:\n", program->functions[function++].name);
        print_instruction(out, program, i, labels);
        fputc('\n', out);
    }
    free(labels);
}

void program_free(Program *program)
{
    free(program->code);
    free(program->functions);
    *program = (Program){0};
}
