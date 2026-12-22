# 3. Change some instructions of U-code

Date: 2026-12-23. Status: accepted.

## Context

The `Ucode` directory shows that the project was meant to generate U-code, a stack machine code known from textbooks. In the textbook version, a function that receives an array gets only its address. It cannot check indexes.

## Decision

The code keeps the names and the block and offset addresses of U-code, with these changes:

- An array is passed as its address and its length. `idx` takes both together with the index, and checks it. It replaces the separate range checks `chkl` and `chkh`.
- `stk` stores and keeps the value, for assignments inside expressions such as `x = a[i] = 1`.
- `ldp`, which prepares a call, and `sym`, which describes a variable, are not needed. The machine finds the parameters from the operands of `proc`, and the names of variables are printed as comments.
- `read` and `write` are instructions instead of functions.

## Consequences

- No program can access memory outside of its arrays, whichever way the array was passed.
- An array parameter takes two words.
- Programs in textbook U-code do not run on this machine. It cannot read U-code anyway, only run what the compiler generated.
