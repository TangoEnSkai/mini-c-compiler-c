# U-code

U-code is the output of the compiler: the instructions of a stack machine. `minic --emit=ucode` prints it, and the [virtual machine](../src/vm.c) runs it. With `-O`, the [optimizer](optimizer.md) makes it shorter first. `minic --trace` shows the machine [step by step](#step-by-step).

The name and most instructions come from the U-code that textbooks use for teaching compilers. [Decision 3](decisions/0003-ucode-instructions.md) explains the differences.

## The machine

The memory is a stack of 32-bit integers. At the bottom are the global variables. Every active call adds its parameters, its local variables and its temporary values.

```text
 ┌──────────────────┬────────────┬────────┬───────────┬────────────┬────────┬───────────┐
 │ global variables │ parameters │ locals │ temporary │ parameters │ locals │ temporary │ ─►
 └──────────────────┴────────────┴────────┴───────────┴────────────┴────────┴───────────┘
   block 1            main                              block 2: the current call
```

A variable is addressed by a block and an offset. Block 1 holds the global variables, and block 2 the parameters and local variables of the current call. The places where calls return to are kept outside of the memory, so that no program can overwrite them.

## Instructions

The columns *before* and *after* show the top of the stack, with the last value on the right.

### Programs and functions

| Instruction | Before | After | Description |
|---|---|---|---|
| `bgn n` | | | Starts the program. Reserves `n` words for global variables and sets them to 0. |
| `end` | | | Ends the program. |
| `call f` | arguments | result | Calls the function `f`. |
| `proc p l` | | | Starts a function. The `p` words on top of the stack are its parameters. Reserves `l` words for local variables and sets them to 0. |
| `ret` | | | Returns from a function without a result. Removes everything that belongs to the call. |
| `retv` | x | | Returns from a function with the result `x`. |

### Loading and storing

| Instruction | Before | After | Description |
|---|---|---|---|
| `ldc n` | | n | Loads a constant. |
| `lod b o` | | x | Loads the variable at offset `o` of block `b`. |
| `str b o` | x | | Stores into the variable at offset `o` of block `b`. |
| `lda b o` | | address | Loads the address of a variable. |
| `idx` | address length i | address + i | Finds an element of an array. It is an error if `i` is not between 0 and `length` - 1. |
| `ldi` | address | x | Loads the word at an address. |
| `sti` | address x | | Stores a word at an address. |
| `stk` | address x | x | Stores a word at an address, and keeps it on the stack. |
| `dup` | x | x x | Copies the top of the stack. |
| `pop` | x | | Removes the top of the stack. |

### Calculating and comparing

| Instruction | Before | After | Description |
|---|---|---|---|
| `add` `sub` `mult` `div` `mod` | x y | x op y | Arithmetic. Results wrap around at 32 bits. It is an error to divide by 0. |
| `neg` `inc` `dec` | x | -x, x + 1, x - 1 | |
| `not` | x | 1 or 0 | 1 if `x` is 0 |
| `eq` `ne` `lt` `le` `gt` `ge` | x y | 1 or 0 | Compares `x` with `y`. |

### Jumping

| Instruction | Before | After | Description |
|---|---|---|---|
| `ujp l` | | | Continues at the label `l`. |
| `tjp l` | x | | Continues at the label `l` if `x` is not 0. |
| `fjp l` | x | | Continues at the label `l` if `x` is 0. |

### Input and output

| Instruction | Before | After | Description |
|---|---|---|---|
| `read` | | x | Reads a number. |
| `write` | x | | Prints a number. |

## Examples

### Loops and conditions

A loop tests its condition at the start. `&&` and `||` become jumps, so that the right side is skipped if the left side decides.

```console
$ printf 'void main() { int i = 3; while (i > 0 && i != 7) i--; }' | ./minic --emit=ucode - | tail -n +5
main:
        proc  0 1
        ldc   3
        str   2 0         ; i
$1:     lod   2 0         ; i
        ldc   0
        gt
        fjp   $2
        lod   2 0         ; i
        ldc   7
        ne
        fjp   $2
        lod   2 0         ; i
        dec
        str   2 0         ; i
        ujp   $1
$2:     ret
```

### Arrays

An array is represented by two words, its address and its length. As a parameter it takes two words, so that a function can check indexes without knowing which array it received.

```console
$ printf 'int a[5]; void f(int p[]) { p[1] += 2; } void main() { f(a); }' | ./minic --emit=ucode - | tail -n +5
f:
        proc  2 0
        lod   2 0         ; p
        lod   2 1         ; p
        ldc   1
        idx
        dup
        ldi
        ldc   2
        add
        sti
        ret

main:
        proc  0 0
        lda   1 0         ; a
        ldc   5
        call  f
        ret
```

## Step by step

With `--trace`, the machine runs a program and prints every instruction to the standard error. On the left is the position in the source. On the right are the words of the current call *before* the instruction: the variables in brackets, followed by the temporary values.

```console
$ echo 'int twice(int n) { return n * 2; } void main() { write(twice(4) + 1); }' | ./minic --trace -
1:41            bgn   0                   []
1:41            call  main                []
1:41            proc  0 0                 []
1:62            ldc   4                   []
1:56            call  twice               [] 4
1:5             proc  1 0                 [] 4
1:27            lod   2 0         ; n     [4]
1:31            ldc   2                   [4] 4
1:29            mult                      [4] 4 2
1:20            retv                      [4] 8
1:67            ldc   1                   [] 8
1:65            add                       [] 8 1
1:50            write                     [] 9
9
1:41            ret                       []
1:41            end                       []
```

The argument 4 is a temporary value of `main` until `proc` turns it into the parameter `n` of `twice`. After `retv`, the result 8 is on top of the stack of `main`.

Of more than eight variables or temporary values, `...` replaces the rest. A long program prints many lines; `2>&1 | less` helps to look at them.
