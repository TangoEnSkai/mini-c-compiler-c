# Mini-C compiler

A compiler for Mini-C, a small subset of C, written in C11 without dependencies. It translates programs to U-code, the instructions of a simple stack machine, and runs them.

It is a project for learning how compilers work, so every stage can be looked at on its own.

## Quick start

You need a C compiler and `make`. The tests also need Python 3.

```sh
make            # builds ./minic
make test
```

```console
$ ./minic samples/armstrong.mc
153
370
371
407
$ echo "3  30 10 20" | ./minic samples/sort.mc
10
20
30
```

This program prints the first ten Fibonacci numbers:

```c
const int count = 10;

int fibonacci(int n)
{
    if (n < 2) return n;
    return fibonacci(n - 1) + fibonacci(n - 2);
}

void main()
{
    int i;
    while (i < count) write(fibonacci(i++));
}
// prints 0 1 1 2 3 5 8 13 21 34
```

Mini-C has integers, one-dimensional arrays, functions, `if` and `while`. The [language reference](docs/language.md) describes all of it, and how it differs from C.

## Errors

Mistakes are reported with their position, and the compiler continues to find further ones:

```console
$ printf 'const int max = 3;\nvoid main()\n{\n    int a[4]\n    a[0] = 1;\n}\nint f() { retrun 1; }\n' | ./minic -
<stdin>:4:13: error: expected ';' after ']'
    4 |     int a[4]
      |             ^
<stdin>:7:18: error: unexpected '1'
    7 | int f() { retrun 1; }
      |                  ^
$ printf 'const int max = 3;\nvoid main()\n{\n    max = 4;\n    write(mix);\n}\n' | ./minic -
<stdin>:4:5: error: cannot assign to the constant 'max'
    4 |     max = 4;
      |     ^
<stdin>:5:11: error: 'mix' is not declared
    5 |     write(mix);
      |           ^
$ printf 'int a[3];\nvoid main()\n{\n    int i;\n    while (i <= 3) a[i++] = 1;\n}\n' | ./minic -
<stdin>:5:21: runtime error: index 3 is outside of the array, which has the length 3
    5 |     while (i <= 3) a[i++] = 1;
      |                     ^
```

Code that is allowed but probably wrong, such as `if (i = 0)`, causes a [warning](docs/language.md#warnings).

A runtime error inside of functions also shows how the program got there:

```console
$ printf 'int divide(int a, int b) { return a / b; }\nvoid main()\n{\n    write(divide(6, 2));\n    write(divide(6, 0));\n}\n' | ./minic -
3
<stdin>:1:37: runtime error: division by zero
    1 | int divide(int a, int b) { return a / b; }
      |                                     ^
<stdin>:5:11: note: 'divide' was called here
```

The exit status is 0 for success, 1 for an error in the program, 2 for wrong usage or a file that cannot be read or written, and 3 for an error while the program runs.

## How it works

```mermaid
flowchart TD
    src(["program.mc"]) --> scanner

    subgraph minic["minic"]
        scanner["Scanner<br/>scanner.c"]
        parser["Parser<br/>parser.c"]
        sema["Semantic analysis<br/>sema.c"]
        codegen["Code generator<br/>codegen.c"]
        optimizer["Optimizer<br/>optimize.c"]
        vm["Virtual machine<br/>vm.c"]

        scanner -->|tokens| parser
        parser -->|syntax tree| sema
        sema -->|"tree with symbols"| codegen
        codegen -->|U-code| vm
        codegen -->|"U-code, with -O"| optimizer
        optimizer -->|shorter U-code| vm
    end

    vm <--> io(["program input and output"])

    subgraph dev["make grammar, only after a grammar change"]
        gr(["grammar/minic.gr"]) --> gentable["tools/gentable.py"]
        gentable --> tables["grammar.c, grammar.h<br/>checked in"]
    end

    tables -.->|"LALR(1) table"| parser

    scanner & parser & sema -.-> cerr["compile errors<br/>exit status 1"]
    vm -.-> rerr["runtime errors<br/>exit status 3"]
```

| Stage | Source | What it does | `--emit` |
|---|---|---|---|
| Scanner | [scanner.c](src/scanner.c) | Splits the text into tokens | `tokens` |
| Parser | [parser.c](src/parser.c) | Recognizes the grammar with an LALR(1) table and builds the syntax tree | `rules`, `ast` |
| Semantic analysis | [sema.c](src/sema.c) | Finds the declaration of every name and checks types, calls and assignments | |
| Code generator | [codegen.c](src/codegen.c) | Translates the tree to U-code | `ucode` |
| Optimizer | [optimize.c](src/optimize.c) | With the option `-O`, makes the U-code [shorter](docs/optimizer.md) | `ucode` with `-O` |
| Virtual machine | [vm.c](src/vm.c) | Runs U-code and checks array indexes, divisors and the size of the stack | none, but [`--trace`](docs/ucode.md#step-by-step) |

`--emit` prints what a stage produces. Take this line:

```console
$ echo 'int b; void main() { int a; a = b + 1; }' > build/example.mc
$ ./minic --emit=tokens build/example.mc | tail -8
1:29	'a'
1:31	'='
1:33	'b'
1:35	'+'
1:37	'1'
1:38	';'
1:40	'}'
2:1	end of file
$ ./minic --emit=ast build/example.mc | tail -6
            Nonterminal: EXP_ST
               Nonterminal: ASSIGN_OP
                  Terminal: a
                  Nonterminal: ADD
                     Terminal: b
                     Terminal: 1
$ ./minic --emit=ucode build/example.mc
        bgn   1
        call  main
        end

main:
        proc  0 1
        lod   1 0         ; b
        ldc   1
        add
        str   2 0         ; a
        ret
```

`--emit=rules` prints the grammar rules in the order in which the parser reduces them. `--trace` runs the program and prints every instruction with the values on the stack. The [U-code reference](docs/ucode.md) explains the instructions.

The parser contains no knowledge about Mini-C. Its table is generated from [grammar/minic.gr](grammar/minic.gr) by [tools/gentable.py](tools/gentable.py). After a change of the grammar, run `make grammar`.

## Tests

| Command | What it runs |
|---|---|
| `make test` | All tests, including the programs and commands in this documentation |
| `SEED=5 PROGRAMS=10 make test` | The same, with other random programs for the comparison with C |
| `make coverage` | All tests, and how much of the source they cover. Fails below 90% of the lines or branches. Needs clang. |
| `make fuzz SECONDS=60 SEED=1` | Random changes of the sample programs, with checks of the generated and the optimized code |
| `make test BUILD=build/san BIN=build/san/minic SANITIZE=address,undefined` | The tests with sanitizers |

Three tests go beyond examples:

- The generated table is compared entry by entry with the table of numbers that this project started with ([test_grammar.py](tests/test_grammar.py)).
- Random programs have to print the same numbers as when a C compiler translates them ([test_against_c.py](tests/test_against_c.py)).
- The fuzzer checks that the generated code keeps the stack balanced on every path, and that optimized programs do the same as before ([fuzz.c](tests/fuzz.c)).

## More

- [Sample programs](samples/README.md), from prime numbers and digits of pi to shortest paths and Sudoku
- [Index of the documentation](docs/README.md)
- [Language reference](docs/language.md)
- [U-code reference](docs/ucode.md)
- [Design decisions](docs/decisions)
- [Notes on compiler theory](notes)

## License

[MIT](LICENSE)
