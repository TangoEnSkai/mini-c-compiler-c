# 1. Keep the grammar of the original table

Date: 2026-12-23. Status: accepted.

## Context

The project started with a parsing table of 153 states without its grammar. The README and `mini_c.gr` described a different language, with `float` and `for` but without arrays.

## Decision

Mini-C is the language of the table. Its 97 rules were recovered from the table, and a test compares the generated table with the original one.

## Consequences

- The sample programs keep their meaning, and there is an objective check that the rewritten parser is right.
- Oddities of the language remain. Initial values, for example, can only be numbers without a sign.
- `float` and `for` are not part of the language, although the old README mentioned them. They can be added in the grammar file now. The comparison with the original table has to go when that happens.
