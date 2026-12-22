/* The machine that runs U-code. */
#ifndef VM_H
#define VM_H

#include <stdint.h>
#include <stdio.h>

#include "ucode.h"

typedef enum {
    RUN_FINISHED,
    RUN_FAILED, /* a runtime error, which was reported */
    RUN_STOPPED /* max_jumps was reached */
} RunResult;

typedef struct {
    FILE *in, *out;    /* for read and write */
    FILE *errors;      /* for runtime errors */
    const char *file;  /* name of the source file, for runtime errors */
    int64_t max_jumps; /* number of backward jumps and calls to stop after, or 0 for no limit */
} RunOptions;

RunResult run_program(const Program *program, const RunOptions *options);

#endif
