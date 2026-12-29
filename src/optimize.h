/* The optimizer: makes U-code shorter, and leaves out what is never reached. */
#ifndef OPTIMIZE_H
#define OPTIMIZE_H

#include "ucode.h"

/* Changes a program that generate_code returned. What the program does stays the
 * same, including errors at run time and their positions. Only the stack can
 * need less memory, so that a recursion gets deeper before it overflows. */
void optimize(Program *program);

#endif
