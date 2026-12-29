# The Mini-C language

Mini-C is a subset of C, except for the few differences listed [below](#differences-from-c). Its grammar is in [grammar/minic.gr](../grammar/minic.gr).

The examples in this document are complete programs. A comment at the end shows what they print, or the error they cause. The tests check all of them.

## Programs

A program consists of global variables, constants and functions. It starts with the function `main`, which has no parameters. If `main` returns a value, it is ignored.

```c
int total;

void add(int n) { total += n; }

void main()
{
    add(3);
    add(4);
    write(total);
}
// prints 7
```

A function can be called before its definition. A global variable can be used only after its declaration.

```c
void main() { write(x); }
int x;
// error: 1:21: 'x' is not declared
```

Comments are written as `/* ... */`, or as `//` up to the end of the line.

## Values

The only type of values is `int`, a number of 32 bits between -2147483648 and 2147483647. Numbers are written in decimal, in octal after a `0`, or in hexadecimal after `0x`.

```c
void main() { write(255); write(0377); write(0xFF); }
// prints 255 255 255
```

Conditions are integers as well: 0 is false, and everything else is true. Comparisons and logical operators result in 0 or 1.

## Variables and constants

```c
int a, b = 5, list[3];
const int limit = 100;

void main()
{
    int c = 1;
    write(a);
    write(b + c + list[2]);
    write(limit);
}
// prints 0 6 100
```

- The initial value has to be a number. For other values, use an assignment. Arrays cannot have an initial value.
- Global variables without an initial value start at 0. So do local variables, whenever their function is called.
- A constant needs a value, and cannot be assigned to.
- In a block, all declarations come before the first statement.

A declaration is visible in its block, including the blocks inside, where another declaration of the same name can hide it. The parameters of a function and the variables of its outermost block share one scope.

```c
int x = 1;

void main()
{
    int x = 2;
    {
        int x = 3;
        write(x);
    }
    write(x);
}
// prints 3 2
// warning: 1:5: the variable 'x' is never used
```

An initial value is stored each time the declaration is reached. A local variable without one is set to 0 only when the function is called, so inside a loop it keeps its value:

```c
void main()
{
    int i;
    while (i++ < 3) {
        int fresh = 10, kept;
        write(fresh++ + kept++);
    }
}
// prints 10 11 12
```

## Arrays

An array has a fixed length, and its elements are numbered from 0. An index outside of the array ends the program with an error.

```c
int a[3];
void main() { a[2] = 7; write(a[2]); a[3] = 1; }
// prints 7
// warning: 2:39: index 3 is outside of the array, which has the length 3
// runtime error: 2:39: index 3 is outside of the array, which has the length 3
```

An array can be passed to a function, which then works on the array itself, not on a copy. The length in the declaration of a parameter is optional and has no meaning.

```c
void clear(int a[], int length)
{
    while (length > 0) a[--length] = 0;
}

void main()
{
    int a[2];
    a[0] = a[1] = 5;
    clear(a, 2);
    write(a[0] + a[1]);
}
// prints 0
```

## Functions

A function returns an `int`, or nothing if it is declared as `void`. Parameters are integers or arrays. A parameter is a variable of the function, so changing it does not affect the caller.

If a function that returns an `int` ends without a `return` statement, its result is 0. The compiler warns about it.

```c
int find(int a[], int length, int wanted)
{
    int i;
    while (i < length) {
        if (a[i] == wanted) return 1;
        i++;
    }
}

void main()
{
    int a[3];
    a[1] = 8;
    write(find(a, 3, 8));
    write(find(a, 3, 9));
}
// prints 1 0
// warning: 1:5: 'find' can end without a return statement, which makes its result 0
```

Two functions are built in. A program can declare other things with these names.

| Function | Description |
|---|---|
| `int read()` | Reads the next number from the input. Numbers are decimal and separated by white space. It is an error if there is none. |
| `void write(int n)` | Prints a number and a line break. |

## Statements

| Statement | Meaning |
|---|---|
| `expression;` | Evaluates the expression |
| `;` | Does nothing |
| `{ declarations statements }` | A block |
| `if (condition) statement` | |
| `if (condition) statement else statement` | An `else` belongs to the nearest `if` |
| `while (condition) statement` | |
| `return;` and `return expression;` | Leaves the function |

## Expressions

From the tightest binding to the loosest:

| Operators | Associativity | |
|---|---|---|
| `a[i]` `f(x)` `x++` `x--` | left | |
| `-x` `!x` `++x` `--x` | right | |
| `*` `/` `%` | left | |
| `+` `-` | left | |
| `<` `<=` `>` `>=` | left | |
| `==` `!=` | left | |
| `&&` | left | The right side is evaluated only if the left side is true |
| `\|\|` | left | The right side is evaluated only if the left side is false |
| `=` `+=` `-=` `*=` `/=` `%=` | right | Results in the assigned value |

Arithmetic wraps around at 32 bits. Division rounds towards zero, and the remainder has the sign of the dividend. Dividing by zero ends the program with an error.

```c
void main()
{
    int zero;
    write(2147483647 + 1);
    write(-7 / 2);
    write(-7 % 2);
    write(1 / zero);
}
// prints -2147483648 -3 -1
// runtime error: 7:13: division by zero
```

Operands are evaluated from left to right. This includes assignments: the left side is evaluated first, and only once.

```c
int a[2], calls;
int next() { return calls++; }

void main()
{
    a[next()] += 5;
    write(calls);
    write(a[0]);
}
// prints 1 5
```

## Warnings

The compiler warns about code that is allowed, but probably a mistake. The program runs nevertheless. The option `-w` turns warnings off.

| Warning about | Example |
|---|---|
| An assignment as a condition | `if (i = 0)`. If it is meant, write `if ((i = 0))`. |
| A statement without effect | `i == 3;` |
| A statement that is never reached | Anything after `return;` or `while (1) ...` in the same block |
| A variable, constant, parameter or function that is never used | `int f(int n) { return 1; }`. Assigning to a variable is a use, but a function that calls itself is not. |
| An error that is certain, if the program gets there | `n / 0`, or `a[3]` if `a` has the length 3. The compiler calculates with numbers, constants, `+`, `-` and `*`. |
| A body that is only a `;` | `if (i == 0);`. If it is meant, write `{}`. A loop such as `while (read() > 0);`, whose condition does something, is fine. |
| A function that returns an `int` but can end without a `return` statement | `int sign(int n) { if (n < 0) return -1; }` |

```c
void main()
{
    int i = 2;
    if (i = 0) write(1);
    i == 3;
    write(i);
}
// prints 0
// warning: 4:11: the condition is an assignment; use '==' to compare, or add parentheses
// warning: 5:7: this statement has no effect; did you mean '='?
```

## Differences from C

Mini-C defines some things that C leaves undefined:

- Arithmetic wraps around.
- Array indexes are checked, also in functions that receive the array as a parameter.
- Variables without an initial value start at 0.
- The order of evaluation is fixed.

It accepts one thing that C does not: calling a function before its declaration.

It has no other types than `int`, no pointers, strings, structures or arrays of arrays, no `for`, `do`, `switch`, `break`, `continue` or `goto`, no bitwise operators, no `?:` or `,` operator, no declarations of functions without a body, and no preprocessor.

## Limits

| | |
|---|---|
| Nesting of expressions and blocks | about 1,000 levels |
| Global variables | 1,000,000 integers |
| Parameters and local variables of a function | 1,000,000 integers |
| All variables of all active calls together | about 4,000,000 integers |
| Active calls | 250,000 |

Every operator counts as a level, so a sum of more than about 1,000 numbers has to be split into several statements.
