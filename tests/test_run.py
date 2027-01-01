"""Runs programs, from the source to their output."""

import pathlib
import re
import subprocess
import tempfile
import unittest

from minic import MINIC, TestCase, messages, minic


class Run(TestCase):
    options = ["-w"]

    def assert_output(self, source, *numbers, stdin=None):
        self.assertEqual(self.run_program(source, stdin or ""), (0, "".join(f"{n}\n" for n in numbers), ""), source)

    def run_program(self, source, stdin=""):
        """Runs a program from a file, so that its standard input can be used."""
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "t.mc"
            path.write_text(source)
            status, out, err = minic(*self.options, path, stdin=stdin)
        return status, out, messages(err).replace(str(path), "t.mc")

    def assert_values(self, cases, before=""):
        """Checks the values of many expressions with one program."""
        statements = "".join(f"write({source});\n" for source in cases)
        self.assert_output(before + "void main() {\n" + statements + "}", *cases.values())

    def assert_runtime_error(self, source, message, stdin="", out=""):
        status, actual_out, err = self.run_program(source, stdin)
        self.assertEqual((status, actual_out, err.splitlines()[:1]), (3, out, [f"t.mc:{message}"]), source)

    def test_arithmetic(self):
        self.assert_values({
            "1 + 2 * 3 - 4": 3, "(1 + 2) * 3": 9, "10 - 3 - 2": 5, "100 / 10 / 5": 2,
            "7 / 2": 3, "-7 / 2": -3, "7 / -2": -3, "-7 / -2": 3,
            "7 % 2": 1, "-7 % 2": -1, "7 % -2": 1, "-7 % -2": -1, "- -5": 5,
        })  # fmt: skip

    def test_arithmetic_wraps_around(self):
        self.assert_values({
            "2147483647 + 1": -2147483648, "-2147483647 - 2": 2147483647, "65536 * 65536": 0,
            "2147483647 * 2147483647": 1, "-(-2147483647 - 1)": -2147483648,
            "(-2147483647 - 1) / -1": -2147483648, "(-2147483647 - 1) % -1": 0,
        })  # fmt: skip

    def test_comparisons(self):
        self.assert_values({
            "1 < 2": 1, "2 < 1": 0, "1 < 1": 0, "1 <= 1": 1, "2 <= 1": 0, "2 > 1": 1, "1 > 1": 0, "1 >= 1": 1, "0 >= 1": 0,
            "1 == 1": 1, "1 == 2": 0, "1 != 2": 1, "1 != 1": 0, "3 > 2 > 1": 0, "!0": 1, "!5": 0, "!!5": 1,
        })  # fmt: skip

    def test_logical_values(self):
        cases = {}
        for a in (0, 2):
            cases[f"!{a} && 1"] = int(not a)
            for b in (0, 3):
                cases[f"{a} && {b}"] = int(bool(a and b))
                cases[f"{a} || {b}"] = int(bool(a or b))
                cases[f"!({a} && {b})"] = int(not (a and b))
                for c in (0, 4):
                    cases[f"{a} && {b} || {c}"] = int(bool(a and b or c))
                    cases[f"{a} || {b} && {c}"] = int(bool(a or b and c))
                    cases[f"({a} || {b}) && !{c}"] = int(bool((a or b) and not c))
        self.assert_values(cases)
        # The same expressions as conditions.
        source = "".join(f"if ({e}) write(1); else write(0);\n" for e in cases)
        self.assert_output("void main() {" + source + "}", *cases.values())
        source = "".join(f"x = 0; while (({e}) && x < 1) x++; write(x);\n" for e in cases)
        self.assert_output("void main() { int x; " + source + "}", *cases.values())

    def test_short_circuit(self):
        self.assert_output(
            """
            int t(int id, int result) { write(id); return result; }
            void main() {
                t(1, 0) && t(2, 1);
                t(3, 1) || t(4, 1);
                if (t(5, 1) && !t(6, 0) || t(7, 1)) write(100);
                if (!(t(8, 0) || t(9, 0))) write(101);
            }""", 1, 3, 5, 6, 100, 8, 9, 101)  # fmt: skip

    def test_steps(self):
        for name in ("x", "a[1]"):
            with self.subTest(name):
                self.assert_output(
                    f"""
                    int x, a[2];
                    void main() {{
                        {name} = 5;
                        write({name}++); write({name}); write(++{name}); write({name});
                        write({name}--); write({name}); write(--{name}); write({name});
                        {name}++; ++{name}; {name}--; write({name});
                        {name} = 2147483647; write({name}++); write({name}); write({name}--); write({name});
                    }}""", 5, 6, 7, 7, 7, 6, 5, 5, 6, 2147483647, -2147483648, -2147483648, 2147483647)  # fmt: skip

    def test_assignments(self):
        for name in ("x", "a[1]"):
            with self.subTest(name):
                self.assert_output(
                    f"""
                    int x, a[2];
                    void main() {{
                        int y;
                        write({name} = 17); write({name} += 5); write({name} -= 2);
                        write({name} *= 3); write({name} /= 7); write({name} %= 5);
                        {name} = 17; {name} += 5; {name} -= 2; {name} *= 3; {name} /= 7; {name} %= 5; write({name});
                        y = {name} = 9; write(y + {name});
                    }}""", 17, 22, 20, 60, 8, 3, 3, 18)  # fmt: skip

    def test_operands_are_evaluated_once_and_in_order(self):
        self.assert_output(
            """
            int a[3], x;
            int t(int id, int result) { write(id); return result; }
            int change() { x = 100; a[1] = 100; return 1; }
            void main() {
                a[t(1, 1)] += t(2, 5);
                a[t(3, 1)]++;
                write(a[t(4, 1)] = t(5, 7) + t(6, 1));
                x = 5; x += change(); write(x);
                a[1] = 5; a[1] += change(); write(a[1]);
            }""", 1, 2, 3, 4, 5, 6, 8, 6, 6)  # fmt: skip

    def test_statements(self):
        self.assert_output(
            """
            void main() {
                int i = 0;
                while (i < 6) {
                    if (i == 0) write(0);
                    else if (i % 2) { ; }
                    else { write(i); write(-i); }
                    ++i;
                }
                while (0) write(99);
                if (1) if (0) write(1); else write(2);
                {}
            }""", 0, 2, -2, 4, -4, 2)  # fmt: skip

    def test_variables(self):
        self.assert_output(
            """
            int g = 7, zero, ga[3];
            const int c = 0x10;
            void main() {
                int x = 1, y, a[3];
                write(g + c); write(zero); write(ga[2]); write(y); write(a[2]);
                { int x = 2; int c = 3; write(x + c); x = 50; }
                { int z; write(x); }
                a[0] = 1; a[1] = 2; a[2] = 3; ga[a[0]] = a[a[a[0]]];
                write(ga[0]); write(ga[1]); write(ga[2]);
                while (x < 4) { int fresh = 10; fresh += x; write(fresh); x++; }
            }""", 23, 0, 0, 0, 0, 5, 1, 0, 3, 0, 11, 12, 13)  # fmt: skip

    def test_functions(self):
        self.assert_output(
            """
            void main() {
                write(fib(20)); write(even(7)); write(sub(sub(10, 3), 4));
                nothing(); write(no_return(1)); write(no_return(0));
            }
            int fib(int n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); }
            int even(int n) { if (n == 0) return 1; return odd(n - 1); }
            int odd(int n) { if (n == 0) return 0; return even(n - 1); }
            int sub(int a, int b) { int c; c = a; a = 0; return c - b; }
            void nothing() { return; }
            int no_return(int x) { if (x) return 5; }
            """, 6765, 0, 3, 5, 0)  # fmt: skip

    def test_array_parameters(self):
        self.assert_output(
            """
            int g[4];
            void fill(int a[], int n) { int i; while (i < n) { a[i] = i * i; i++; } }
            int sum(int before, int a[4], int n) { if (n == 0) return before; return sum(before + a[n - 1], a, n - 1); }
            void main() { int l[10]; fill(g, 4); fill(l, 10); write(sum(0, g, 4)); write(sum(1000, l, 10)); }
            """, 14, 1285)  # fmt: skip

    def test_locals_start_at_zero_in_every_call(self):
        self.assert_output("void f() { int x, a[2]; write(x + a[1]); x = a[1] = 9; } void main() { f(); f(); }", 0, 0)

    def test_read(self):
        echo = "void main() { int n; n = read(); while (n-- > 0) write(read()); }"
        self.assert_output(echo, 5, -6, 7, 2147483647, -2147483648, 0,
                           stdin=" 6 5\t-6\r\n\n+7 2147483647 -2147483648 -0")  # fmt: skip
        read = "void main() { write(1);\n  read(); }"
        self.assert_runtime_error(read, "2:3: runtime error: no input left to read", " \n", "1\n")
        self.assert_runtime_error(read, "2:3: runtime error: the input is not a number", "x", "1\n")
        self.assert_runtime_error(read, "2:3: runtime error: the input is not a number", "-", "1\n")
        for number in ("2147483648", "21474836470", "-2147483649", "-21474836480", "9" * 50):
            self.assert_runtime_error(read, "2:3: runtime error: the number in the input is too large", number, "1\n")

    def test_division_by_zero(self):
        for operator in ("/", "%"):
            source = f"void main() {{ int x = 1, z; write(5);\n  x = x {operator} z; }}"
            self.assert_runtime_error(source, "2:9: runtime error: division by zero", out="5\n")
            source = f"void main() {{ int x = 1, z;\n  x {operator}= z; }}"
            self.assert_runtime_error(source, "2:5: runtime error: division by zero")

    def test_array_bounds(self):
        message = "2:{}: runtime error: index {} is outside of the array, which has the length 3"
        for index in (3, -1, 2147483647, -2147483648):
            for source, column in (("a[i] = 1", 2), ("write(a[i])", 8), ("a[i]++", 2), ("f(a, i)", 0)):
                source = f"int f(int p[], int i) {{ return\n p[i]; }} void main() {{ int a[3], i = 0; i = {index} ;\n{source}; }}"
                with self.subTest(source):
                    status, out, err = self.run_program(source.replace("-2147483648", "-2147483647 - 1"))
                    want = message.format(column, index).replace("2:", "3:", 1) if column else message.format(3, index)
                    self.assertEqual((status, out, err.splitlines()[0]), (3, "", f"t.mc:{want}"))

    def test_active_calls(self):
        source = ("int d(int a, int b) { return a / b; }\nint g(int x) {\n  d(1, 1);\n  return 1 + d(x, 0);\n}\n"
                  "void main() {\n  d(2, 1);\n  write(g(1));\n}")  # fmt: skip
        self.assertEqual(self.run_program(source), (3, "", (
            "t.mc:1:32: runtime error: division by zero\n"
            "t.mc:4:14: note: 'd' was called here\n"
            "t.mc:8:9: note: 'g' was called here\n")))  # fmt: skip
        self.assertEqual(self.run_program("void main() { 1 / 0; }"), (3, "", "t.mc:1:17: runtime error: division by zero\n"))

    def test_active_calls_of_a_recursion(self):
        for depth in (1, 9, 10, 11, 12, 100):
            with self.subTest(depth):
                # Every call is made from the same place, except the first.
                source = f"int f(int n) {{ if (n == 1) return 1 / 0; return f(n - 1); }}\nvoid main() {{ f({depth}); }}"
                notes = self.run_program(source)[2].splitlines()[1:]
                call = "t.mc:1:49: note: 'f' was called here"
                first = "t.mc:2:15: note: 'f' was called here"
                if depth <= 11:
                    self.assertEqual(notes, [call] * (depth - 1) + [first])
                else:
                    self.assertEqual(notes, [call] * 5 + [f"t.mc: note: {depth - 10} more calls"] + [call] * 4 + [first])

    def test_stack_overflow(self):
        self.assert_output("int f(int n) { if (n == 0) return 0; return 1 + f(n - 1); } void main() { write(f(200000)); }", 200000)
        for source, position in {
            "void f() {\n f(); } void main() { f(); }": "2:2",
            "void f(int n) { int a[1000];\n f(n); } void main() { f(1); }": "1:6",
            "int f(int n) { return n +\n f(n); } void main() { f(1); }": "2:2",
        }.items():
            with self.subTest(source):
                self.assert_runtime_error(source, f"{position}: runtime error: stack overflow")
        # Temporary values can also fill the memory, before there are too many calls.
        source = "int f() { return " + "1+(" * 20 + "f()" + ")" * 20 + "; } void main() { f(); }"
        status, out, err = self.run_program(source)
        self.assertEqual((status, out), (3, ""))
        self.assertRegex(err, r"^t\.mc:1:\d+: runtime error: stack overflow\n")


class RunOptimized(Run):
    """Optimized programs have to do the same."""

    options = ["-w", "-O"]


class Trace(TestCase):
    def trace(self, source, *args, stdin=""):
        with tempfile.TemporaryDirectory() as tmp:
            file = pathlib.Path(tmp, "t.mc")
            file.write_text(source)
            return minic("-w", "--trace", *args, file, stdin=stdin)

    def words(self, source, *args):
        """Returns the instruction and the words of every step of a program."""
        steps = re.findall(r"^\d+:\d+ +(?:\$\d+:)? *(\w+).*?(\[.*)$", self.trace(source, *args)[2], re.M)
        return [f"{name} {words}" for name, words in steps]

    def test_steps(self):
        source = "int b = 2;\nint f(int x) { return x * b; }\nvoid main() { int a; a = f(b + 1); write(a); }"
        status, out, err = self.trace(source)
        self.assertEqual((status, out), (0, "6\n"))
        self.assertEqual(err, """\
3:6             bgn   1                   []
1:9             ldc   2                   [0]
1:5             str   1 0         ; b     [0] 2
3:6             call  main                [2]
3:6             proc  0 1                 [2]
3:28            lod   1 0         ; b     [0]
3:32            ldc   1                   [0] 2
3:30            add                       [0] 2 1
3:26            call  f                   [0] 3
2:5             proc  1 0                 [0] 3
2:23            lod   2 0         ; x     [3]
2:27            lod   1 0         ; b     [3] 3
2:25            mult                      [3] 3 2
2:16            retv                      [3] 6
3:22            str   2 0         ; a     [0] 6
3:42            lod   2 0         ; a     [6]
3:36            write                     [6] 6
3:6             ret                       [6]
3:6             end                       [2]
""")

    def test_labels_are_those_of_the_listing(self):
        source = "void main() { int i; while (i < 2) i++; }"
        listing = minic("-w", "--emit=ucode", "-", stdin=source)[1]
        self.assertIn("$1:     lod   2 0         ; i\n", listing)
        self.assertEqual(self.trace(source)[2].count("$1:     lod   2 0         ; i     ["), 3)

    def test_many_words_are_shortened(self):
        self.assertIn("ret [1 0 0 0 0 0 0 0 ...]", self.words("void main() { int a[9]; a[0] = 1; }"))
        self.assertIn("ret [1 0 0 0 0 0 0 0]", self.words("void main() { int a[8]; a[0] = 1; }"))
        steps = self.words("void main() { int x; x = 1+(2+(3+(4+(5+(6+(7+(8+(9+x)))))))); }")
        self.assertIn("lod [0] ... 2 3 4 5 6 7 8 9", steps)
        self.assertIn("ldc [0] 1 2 3 4 5 6 7 8", steps)

    def test_optimized_code(self):
        source = "void main() { write(2 * 3); }"
        self.assertEqual(self.words(source), ["bgn []", "call []", "proc []", "ldc []", "ldc [] 2", "mult [] 2 3", "write [] 6", "ret []", "end []"])
        self.assertEqual(self.words(source, "-O"), ["bgn []", "call []", "proc []", "ldc []", "write [] 6", "ret []", "end []"])

    def test_errors_come_last(self):
        status, out, err = self.trace("void main() { write(1);\n write(read()); }", stdin="x")
        self.assertEqual((status, out), (3, "1\n"))
        self.assertRegex(err, r"2:8             read                      \[\]\n.*t\.mc:2:8: runtime error: the input is not a number\n")

    def test_output_appears_between_the_steps(self):
        done = subprocess.run([MINIC, "--trace", "-"], input=b"void main() { write(7); write(8); }", stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=60)  # fmt: skip
        lines = [line.split() for line in done.stdout.decode().splitlines()]
        self.assertEqual([line[1] if len(line) > 1 else line[0] for line in lines][4:8], ["write", "7", "ldc", "write"])


class Listing(TestCase):
    def test_ucode(self):
        source = "int g; void main() { int a[2]; a[1] = f(a, g); if (g) g++; } int f(int p[], int n) { return -p[n]; }"
        listing = """\
        bgn   1
        call  main
        end

main:
        proc  0 2
        lda   2 0         ; a
        ldc   2
        ldc   1
        idx
        lda   2 0         ; a
        ldc   2
        lod   1 0         ; g
        call  f
        sti
        lod   1 0         ; g
        fjp   $1
        lod   1 0         ; g
        inc
        str   1 0         ; g
$1:     ret

f:
        proc  3 0
        lod   2 0         ; p
        lod   2 1         ; p
        lod   2 2         ; n
        idx
        ldi
        neg
        retv
        ldc   0
        retv
"""
        self.assertEqual(minic("--emit=ucode", "-", stdin=source), (0, listing, ""))


if __name__ == "__main__":
    unittest.main()
