# 2. Generate the parsing table with a script in this repository

Date: 2026-12-23. Status: accepted.

## Context

The grammar needs to be readable and changeable. The usual ways are Bison, or a parser written by hand.

## Decision

`tools/gentable.py`, a Python script without dependencies, generates an LALR(1) table from `grammar/minic.gr`. The generated C files are checked in, and a test fails if they are out of date.

The script is not written in C like the compiler, because it is a tool for development and not a part of `minic`:

- Constructing the table is mostly work with sets and maps. Python has them built in; in C, they would have to be written first and would hide the algorithm.
- It runs only after a change of the grammar, so its speed does not matter.
- The tests are written in Python too. They import the generator to compare its table with the original.

## Consequences

- The construction of the table, the most interesting part of an LR parser, is part of the project. Bison would hide it.
- The table can be compared with the original, which a parser written by hand would not allow.
- Building needs only a C compiler. Python is needed for the tests and for changes of the grammar.
- The generator supports what this grammar needs. It has no precedence rules, for example.
