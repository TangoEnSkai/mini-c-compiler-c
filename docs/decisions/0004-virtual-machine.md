# 4. Run U-code in a virtual machine

Date: 2026-12-23. Status: accepted. [Decision 5](0005-optimizer.md) adds an optional optimizer.

## Context

The generated code has to run somewhere, or it cannot be tested. It could be translated further to machine code, or interpreted.

## Decision

`minic` runs the generated U-code in a virtual machine. It does not generate machine code and does not optimize.

## Consequences

- The compiler works the same on every platform.
- Errors at run time can be reported with their position in the source.
- Programs run much slower than machine code. This does not matter for programs of this size.
- Because Mini-C is nearly a subset of C, a C compiler can check the results. `tests/test_against_c.py` does that with random programs.
