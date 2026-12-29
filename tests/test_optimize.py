"""Checks which code the optimizer generates. That it does not change what programs
do is checked by test_run.py, test_against_c.py and fuzz.c."""

import re
import unittest

from minic import TestCase, minic


class Optimizer(TestCase):
    def code(self, source):
        """Returns the optimized code from the start of main, without comments, on one line."""
        status, out, err = minic("-w", "-O", "--emit=ucode", "-", stdin=source)
        self.assertEqual((status, err), (0, ""), source)
        lines = re.sub(r" *;.*", "", out[out.index("main:\n") + 6 :]).splitlines()
        return ", ".join(" ".join(line.split()) for line in lines[1:])

    def check(self, cases):
        """Each case is a statement and its code."""
        before = "const int two = 2; int g; int a[3];\nint f() { return g; }\n"
        for source, want in cases.items():
            with self.subTest(source):
                self.assertEqual(self.code(f"{before}void main() {{ {source} }}"), (want + ", ret").removeprefix(", ").replace(":, ", ": "))

    def test_constants(self):
        self.check({
            "write(2 * 3 + 4);": "ldc 10, write",
            "write(-(two - 5) % 2);": "ldc 1, write",
            "write(2147483647 + 1);": "ldc -2147483648, write",
            "write((-2147483647 - 1) / -1);": "ldc -2147483648, write",
            "write(!(1 < 2));": "ldc 0, write",
            "write(1 / 0);": "ldc 1, ldc 0, div, write",
            "write(1 % (two - 2));": "ldc 1, ldc 0, mod, write",
        })  # fmt: skip

    def test_neutral_operations(self):
        self.check({
            "write(g + 0);": "lod 1 0, write",
            "write(g - 0);": "lod 1 0, write",
            "write(g * 1 / 1);": "lod 1 0, write",
            "write(g + 1);": "lod 1 0, inc, write",
            "write(g - 1);": "lod 1 0, dec, write",
            "write(g * 0);": "lod 1 0, ldc 0, mult, write",
            "write(g % 1);": "lod 1 0, ldc 1, mod, write",
        })  # fmt: skip

    def test_comparisons(self):
        self.check({
            "write(g == 0);": "lod 1 0, not, write",
            "write(!(g < 5));": "lod 1 0, ldc 5, ge, write",
            "write(!(g >= 5));": "lod 1 0, ldc 5, lt, write",
            "write(!(g > 5));": "lod 1 0, ldc 5, le, write",
            "write(!(g <= 5));": "lod 1 0, ldc 5, gt, write",
            "write(!(g == 5));": "lod 1 0, ldc 5, ne, write",
            "write(!(g != 5));": "lod 1 0, ldc 5, eq, write",
            "if (g != 0) f();": "lod 1 0, fjp $1, call f, pop, $1:",
            "if (g == 0) f();": "lod 1 0, tjp $1, call f, pop, $1:",
        })  # fmt: skip

    def test_arrays(self):
        self.check({
            "write(a[2]);": "lod 1 3, write",
            "a[two - 1] = 5;": "lda 1 2, ldc 5, sti",
            "a[1] += 5;": "lda 1 2, lod 1 2, ldc 5, add, sti",
            "write(a[3]);": "lda 1 1, ldc 3, ldc 3, idx, ldi, write",
            "write(a[-1]);": "lda 1 1, ldc 3, ldc -1, idx, ldi, write",
        })  # fmt: skip

    def test_unused_values(self):
        self.check({
            "g + 1; -g; a[1]; g < g * (g - 1);": "",
            "g + f();": "lod 1 0, call f, pop, pop",
            "f() * 5;": "call f, pop",
            "g / 5;": "lod 1 0, ldc 5, div, pop",
            "a[g];": "lda 1 1, ldc 3, lod 1 0, idx, pop",
            "read();": "read, pop",
            "(a[1] = 5) + 1;": "lda 1 2, ldc 5, sti",
        })  # fmt: skip

    def test_jumps(self):
        self.check({
            "while (g) { if (g < 5) f(); else g = 5; }": (
                "$1: lod 1 0, fjp $3, lod 1 0, ldc 5, lt, fjp $2, call f, pop, ujp $1, "
                "$2: ldc 5, str 1 0, ujp $1, $3:"),
            "if (g) {} else {}": "",
            "if (g) { if (a[g]) {} }": "lod 1 0, fjp $1, lda 1 1, ldc 3, lod 1 0, idx, pop, $1:",
            "if (g) f(); else return;": "lod 1 0, fjp $1, call f, pop, $1:",
            "if (g) return; f();": "lod 1 0, fjp $1, ret, $1: call f, pop",
        })  # fmt: skip

    def test_conditions_that_are_constant(self):
        self.check({
            "if (1) f(); else g = 1;": "call f, pop",
            "if (two < 2) f(); else g = 1;": "ldc 1, str 1 0",
            "while (0) f();": "",
            "if (g && 0) f();": "",
        })  # fmt: skip

    def test_endless_loops_stay(self):
        self.assertEqual(self.code("void main() { while (1); }"), "$1: ujp $1")
        self.assertEqual(self.code("void main() { while (1) while (1) {} }"), "$1: ujp $1")
        self.assertEqual(self.code("void main() { while (1) write(1); write(2); }"), "$1: ldc 1, write, ujp $1")

    def test_code_that_is_never_reached(self):
        self.check({
            "return; f();": "",
            "while (1) { return; g = 1; } g = 2;": "",
        })  # fmt: skip
        source = "int f() { return 1; } int unused() { return g(); } int g() { return unused(); } void main() { write(f()); }"
        _, out, _ = minic("-w", "-O", "--emit=ucode", "-", stdin=source)
        self.assertEqual(re.findall(r"^(\w+):", out, re.M), ["f", "main"])
        self.assertEqual(re.findall(r"call +(\w+)", out), ["main", "f"])
        source = "void a() { b(); } void unused() {} void b() { write(1); } void main() { a(); }"
        self.assertEqual(minic("-w", "-O", "-", stdin=source), (0, "1\n", ""))

    def test_other_stages_ignore_the_option(self):
        self.assertEqual(minic("-O", "--emit=ast", "-", stdin="void main() { 1 + 1; }"),
                         minic("--emit=ast", "-", stdin="void main() { 1 + 1; }"))  # fmt: skip


if __name__ == "__main__":
    unittest.main()
