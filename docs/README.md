# Documentation

The [README](../README.md) shows how to build and use the compiler, and how its stages work together. The documents here go into detail.

## Reference

| Document | What it answers |
|---|---|
| [The Mini-C language](language.md) | What can a program contain, and what does it mean? |
| [U-code](ucode.md) | What does the compiler generate, and how does the machine run it? |
| [The optimizer](optimizer.md) | What does the option `-O` change? |

Often needed:

- Language: [statements](language.md#statements), [expressions](language.md#expressions), [warnings](language.md#warnings), [differences from C](language.md#differences-from-c), [limits](language.md#limits)
- U-code: [the machine](ucode.md#the-machine), [instructions](ucode.md#instructions), [examples](ucode.md#examples), [step by step](ucode.md#step-by-step)

## Design decisions

[Why the project is the way it is](decisions/README.md):

1. [Keep the grammar of the original table](decisions/0001-keep-the-grammar.md)
2. [Generate the parsing table with a script in this repository](decisions/0002-table-generator.md)
3. [Change some instructions of U-code](decisions/0003-ucode-instructions.md)
4. [Run U-code in a virtual machine](decisions/0004-virtual-machine.md)
5. [Optimize U-code, but only on request](decisions/0005-optimizer.md)

## Elsewhere

- [grammar/minic.gr](../grammar/minic.gr): the grammar, with an explanation of its format
- [samples](../samples/README.md): complete programs, with the mathematics and the algorithms behind them
- [notes](../notes/README.md): notes on the theory behind compilers in general
