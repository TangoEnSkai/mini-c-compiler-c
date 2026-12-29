"""Compares Mini-C with a C compiler on random programs.

Mini-C is nearly a subset of C, so both have to print the same numbers. The
programs avoid what C leaves undefined: the generator bounds divisors and
indexes, uses side effects only where C defines their order, and the option
-fwrapv makes arithmetic wrap around.
"""

import os
import pathlib
import random
import shutil
import subprocess
import tempfile
import unittest

from minic import TestCase, minic

CC = os.environ.get("CC", "cc")
PRELUDE = "#include <stdio.h>\n#define write(x) printf(\"%d\\n\", x)\n"
FUNCTIONS = 150


class Generator:
    def __init__(self, seed):
        self.random = random.Random(seed)
        self.function = 0

    def variable(self):
        return self.random.choice(["x", "y", "z", "g", f"a[{self.index()}]", f"ga[{self.index()}]", f"p[{self.index()}]"])

    def index(self):
        name = self.random.choice("xyzg")
        return self.random.choice([str(self.random.randrange(5)), f"({name} % 5 + 5) % 5"])

    def number(self):
        return str(self.random.choice([0, 1, 2, 3, 7, 10, 255, 65536, 2147483647, self.random.randrange(1 << 31)]))

    def expression(self, depth):
        """Returns an expression without side effects, except inside logical operators."""
        r = self.random
        if depth == 0 or r.random() < 0.1:
            return self.variable() if r.random() < 0.7 else self.number()
        left = self.expression(depth - 1)
        kind = r.randrange(10)
        if kind < 4:
            return f"({left} {r.choice(['+', '-', '*'])} {self.expression(depth - 1)})"
        if kind == 4:
            divisor = r.choice([str(r.randrange(2, 100)), f"({self.expression(depth - 1)} % 9 + 12)"])
            return f"({left} {r.choice('/%')} {divisor})"
        if kind < 7:
            return f"({left} {r.choice(['<', '<=', '>', '>=', '==', '!='])} {self.expression(depth - 1)})"
        if kind == 7:
            return f"({left} {r.choice(['&&', '||'])} {self.expression(depth - 1)})"
        return f"{r.choice(['-', '!'])}({left})"

    def condition(self):
        """Returns a condition whose operands have side effects; && and || order them."""
        r = self.random
        parts = [self.expression(2), f"t({self.expression(1)})", f"{self.variable()}++ > 3", f"!(--{r.choice('xyz')})"]
        return f"{r.choice(parts)} {r.choice(['&&', '||'])} {r.choice(parts)} {r.choice(['&&', '||'])} {r.choice(parts)}"

    def statement(self, depth):
        r = self.random
        kind = r.randrange(9 if depth else 6)
        if kind < 2:
            return f"{self.variable()} {r.choice(['=', '+=', '-=', '*='])} {self.expression(3)};"
        if kind == 2:
            return f"{self.variable()} {r.choice(['/=', '%='])} {r.randrange(2, 50)};"
        if kind == 3:
            return r.choice(["{}++;", "{}--;", "++{};", "--{};"]).format(self.variable())
        if kind == 4:
            return f"{r.choice('xyz')} = {r.choice(['{}++', '--{}'])};".format(r.choice(["g", "a[1]", "ga[2]"]))
        if kind == 5:
            return f"write({self.expression(3)});"
        block = " ".join(self.statement(depth - 1) for _ in range(r.randrange(1, 4)))
        if kind == 6:
            return f"if ({self.condition()}) {{ {block} }}"
        if kind == 7:
            return f"if ({self.expression(2)}) {{ {block} }} else {{ {self.statement(depth - 1)} }}"
        return f"{{ int n = 0; while (n < {r.randrange(1, 6)} && ({self.condition()} || n < 2)) {{ n++; {block} }} write(n); }}"

    def program(self):
        source = "int g = 3; int ga[5];\nint t(int x) { write(x); g += 1; return x; }\n"
        for i in range(FUNCTIONS):
            body = "\n  ".join(self.statement(2) for _ in range(5))
            source += f"int f{i}(int x, int p[]) {{\n  int y = {i}, z = 0, a[5]; a[0] = a[1] = a[2] = a[3] = a[4] = x;\n"
            source += f"  {body}\n  write(x); write(y); write(z); write(g); write(a[1]); return {self.expression(2)};\n}}\n"
        calls = "\n  ".join(f"write(f{i}({self.random.randrange(-100, 100)}, ga));" for i in range(FUNCTIONS))
        return source + f"int main() {{\n  {calls}\n  return 0;\n}}\n"


@unittest.skipUnless(shutil.which(CC), "needs a C compiler")
class AgainstC(TestCase):
    def test_random_programs(self):
        first = int(os.environ.get("SEED", "1"))
        for seed in range(first, first + int(os.environ.get("PROGRAMS", "2"))):
            with self.subTest(seed=seed), tempfile.TemporaryDirectory() as tmp:
                source, c, binary = (pathlib.Path(tmp) / name for name in ("t.mc", "t.c", "t"))
                program = Generator(seed).program()
                source.write_text(program)
                c.write_text(PRELUDE + program)
                subprocess.run([CC, "-w", "-O0", "-fwrapv", "-o", binary, c], check=True, timeout=60)
                want = subprocess.run([binary], capture_output=True, check=True, timeout=60).stdout.decode()
                self.assertGreater(len(want.splitlines()), 5 * FUNCTIONS)
                status, out, err = minic("-w", source)
                self.assertEqual((status, err), (0, ""))
                self.assertEqual(minic("-w", "-O", source), (0, out, ""), "-O changes what the program does")
                if out != want:
                    lines = zip(want.splitlines(), out.splitlines())
                    line = next((i for i, (a, b) in enumerate(lines, 1) if a != b), "the end")
                    self.fail(f"the output differs from C at line {line}; run with SEED={seed}")


if __name__ == "__main__":
    unittest.main()
