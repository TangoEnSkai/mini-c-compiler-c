# 5. Optimize U-code, but only on request

Date: 2026-12-29. Status: accepted. Changes [decision 4](0004-virtual-machine.md), which said that the compiler does not optimize.

## Context

The code optimizer is a stage of its own in every description of a compiler, also in the [notes](../../notes/README.md) of this project. Here it was missing. The generated code has obvious room for it: `2 * 3 + 4` became five instructions.

## Decision

An optimizer works between the code generator and the virtual machine. It reads U-code and writes U-code, and it runs only with the option `-O`.

It looks at short sequences of instructions, at jumps, and at what can be reached. It does not follow values from one block to another.

## Consequences

- `--emit=ucode` with and without `-O` shows what the optimizer does. That is its main purpose, so it is not the default.
- It works on instructions instead of the syntax tree, so it also finds what the code generator leaves behind, such as jumps to jumps. The code generator stays simple.
- A program does the same with and without `-O`, including its errors and their positions. The optimizer never removes an instruction that can fail. The machine and the optimizer share their arithmetic, and the tests and the fuzzer compare both ways to run a program.
- One difference is allowed: optimized code can need less memory, so a recursion can get deeper before the stack overflows.
- Programs hardly get faster, about 3% in a loop over an array. Most of their time goes into loading variables and checking indexes, which needs an analysis of whole loops or other instructions.
