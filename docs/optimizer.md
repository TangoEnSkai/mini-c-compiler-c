# The optimizer

With the option `-O`, the [optimizer](../src/optimize.c) changes the [U-code](ucode.md) before it is printed or runs. The program becomes shorter and does the same as before. [Decision 5](decisions/0005-optimizer.md) explains why it is optional.

## Example

```console
$ echo 'int a[3]; void main() { if (a[1] != 0) write(2 * 3 + 4); }' > build/optimize.mc
$ ./minic --emit=ucode build/optimize.mc | tail -n +5
main:
        proc  0 0
        lda   1 0         ; a
        ldc   3
        ldc   1
        idx
        ldi
        ldc   0
        ne
        fjp   $1
        ldc   2
        ldc   3
        mult
        ldc   4
        add
        write
$1:     ret
$ ./minic -O --emit=ucode build/optimize.mc | tail -n +5
main:
        proc  0 0
        lod   1 1         ; a
        fjp   $1
        ldc   10
        write
$1:     ret
```

## Short sequences

These rules look at a few instructions in a row. No jump may lead between them. The result of a rule is looked at again together with what comes before it, which is how a nested expression becomes one number.

| Rule | Before | After |
|---|---|---|
| Constant expressions | `ldc 2`, `ldc 3`, `mult` | `ldc 6` |
| Constant conditions | `ldc 1`, `fjp l` | |
| | `ldc 0`, `fjp l` | `ujp l` |
| Constant indexes | `lda 1 0`, `ldc 3`, `ldc 2`, `idx` | `lda 1 2` |
| Known addresses | `lda 1 2`, `ldi` | `lod 1 2` |
| Neutral operations | `ldc 0`, `add` | |
| | `ldc 1`, `mult` | |
| Shorter instructions | `ldc 1`, `add` | `inc` |
| | `ldc 0`, `eq` | `not` |
| Negated conditions | `lt`, `not` | `ge` |
| | `not`, `fjp l` | `tjp l` |
| Unused values | `lod 1 0`, `pop` | |
| | `stk`, `pop` | `sti` |

An instruction that can fail stays: a division by 0, and an index outside of the array. The program may never get there, and if it does, it has to report the error.

## Jumps

- A jump to an `ujp` goes to where that one leads. An `ujp` to a return becomes the return.
- A jump to the next instruction disappears. If it had a condition, that is removed from the stack.

## Code that is never reached

Starting at `bgn`, the optimizer follows all jumps and calls. What it does not find is removed, for example the statements after a `return` and functions that are never called.

The three steps are repeated until none of them finds anything, because each can make work for the others: a constant condition leaves code that is never reached, and without that code, a jump can lead to the next instruction.
