/* Code generation: translates a checked syntax tree into U-code. */
#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include "sema.h"
#include "ucode.h"

/* Translates a program that check_program accepted. The names in the result
 * belong to the tree. Release the result with program_free. */
Program generate_code(const Node *tree, const ProgramInfo *info);

#endif
