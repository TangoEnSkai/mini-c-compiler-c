import unittest

from minic import SAMPLES, TestCase, messages, minic


class Sema(TestCase):
    def assert_valid(self, source):
        status, _, err = minic("-w", "--emit=ucode", "-", stdin=source)
        self.assertEqual((status, err), (0, ""), f"source: {source!r}")

    def check_cases(self, cases):
        """Each case is a program without main, and its errors."""
        for source, errors in cases:
            with self.subTest(source):
                self.assert_errors(source + "\nvoid main() {}", *errors)

    def check_statements(self, cases):
        """Each case is a statement in line 3, after some declarations, and its errors."""
        before = ("int g; const int c = 1; int ga[3]; int f(int x) { return x; } void v() {} void va(int p[]) {}\n"
                  "void main() { int i; int a[2];\n")  # fmt: skip
        for source, errors in cases:
            with self.subTest(source):
                if errors:
                    self.assert_errors(before + source + "}", *errors)
                else:
                    self.assert_valid(before + source + "}")

    def test_samples(self):
        for sample in SAMPLES:
            with self.subTest(sample.name):
                self.assertEqual(minic("--emit=ucode", sample)[::2], (0, ""))

    def test_valid_statements(self):
        self.check_statements((source, []) for source in [
            "i = g + c + a[i] + ga[0] + f(i) + -i + !i;",
            "i = a[0] = g = 1;",
            "a[i++] += --ga[f(2)];",
            "(i) = 1; (a[0])++; (a)[0] = 1;",
            "va(a); va(ga); va((a));",
            "v(); f(1); i; 1; a;",
            "write(f(read()));",
            "if (i && !g || a[0] == 1) return; else while (i) { i--; }",
            "return;",
            "{ int i; int a; int f; i = a = f = 1; }",
        ])  # fmt: skip

    def test_names(self):
        self.check_statements([
            ("x = 1;", ["3:1: 'x' is not declared"]),
            ("x = x + y;", ["3:1: 'x' is not declared", "3:9: 'y' is not declared"]),  # x is reported once
            ("{ int x; } x;", ["3:12: 'x' is not declared"]),
            ("x; x(1);", ["3:1: 'x' is not declared"]),
            ("while (1) break;", ["3:11: Mini-C has no 'break'"]),
            ("sizeof(i);", ["3:1: Mini-C has no 'sizeof'"]),
            ("h(1, x);", ["3:1: function 'h' is not declared", "3:6: 'x' is not declared"]),
            ("i = f;", ["3:5: 'f' is a function; call it as f(...)"]),
            ("f = 1;", ["3:1: 'f' is a function; call it as f(...)"]),
            ("i = write;", ["3:5: 'write' is a function; call it as write(...)"]),
            ("i(1);", ["3:1: 'i' is not a function"]),
            ("c();", ["3:1: 'c' is not a function"]),
            ("f(1)(2);", ["3:2: only functions can be called"]),
            ("{ int f; f(1); }", ["3:10: 'f' is not a function"]),
        ])  # fmt: skip

    def test_types(self):
        self.check_statements([
            ("i = a;", ["3:5: expected an integer, not an array"]),
            ("i = a + v();", ["3:5: expected an integer, not an array", "3:10: expected an integer, not a function without a result"]),
            ("if (a) ;", ["3:5: expected an integer, not an array"]),
            ("while (v()) ;", ["3:9: expected an integer, not a function without a result"]),
            ("a[a] = 1;", ["3:3: expected an integer, not an array"]),
            ("i[0] = 1;", ["3:1: expected an array, not an integer"]),
            ("a[0][1] = 1;", ["3:2: expected an array, not an integer"]),
            ("v()[0];", ["3:2: expected an array, not a function without a result"]),
        ])  # fmt: skip

    def test_assignment(self):
        cases = []
        for column, before, after in [(1, "", " = 1;"), (1, "", " *= 1;"), (1, "", "++;"), (1, "", "--;"), (3, "++", ";"), (3, "--", ";")]:
            at = f"3:{column}: "
            cases += [
                (f"{before}c{after}", [at + "cannot assign to the constant 'c'"]),
                (f"{before}a{after}", [at + "cannot assign to the array 'a'; assign to its elements"]),
                (f"{before}1{after}", [at + "cannot assign to this expression"]),
                (f"{before}f(1){after}", [f"3:{column + 1}: cannot assign to this expression"]),
                (f"{before}x{after}", [at + "'x' is not declared"]),
            ]
        self.check_statements(cases + [("(i + 1) = 2;", ["3:4: cannot assign to this expression"])])

    def test_calls(self):
        self.check_statements([
            ("f();", ["3:1: 'f' takes 1 argument, not 0"]),
            ("f(1, 2);", ["3:1: 'f' takes 1 argument, not 2"]),
            ("v(1);", ["3:1: 'v' takes 0 arguments, not 1"]),
            ("write();", ["3:1: 'write' takes 1 argument, not 0"]),
            ("read(1);", ["3:1: 'read' takes 0 arguments, not 1"]),
            ("f(a);", ["3:3: argument 1 of 'f' has to be an integer, not an array"]),
            ("va(1);", ["3:4: argument 1 of 'va' has to be an array, not an integer"]),
            ("write(v());", ["3:8: argument 1 of 'write' has to be an integer, not a function without a result"]),
        ])  # fmt: skip

    def test_declarations(self):
        self.check_cases([
            ("int a; int a;", ["1:12: 'a' is already declared in line 1"]),
            ("int a, a;", ["1:8: 'a' is already declared in line 1"]),
            ("int f() {}\nint f;", ["2:5: 'f' is already declared in line 1"]),
            ("void f() {}\nvoid f() {}", ["2:6: 'f' is already declared in line 1"]),
            ("void f(int x, int x) {}", ["1:19: 'x' is already declared in line 1"]),
            ("void f(int x) { int x; }", ["1:21: 'x' is already declared in line 1"]),
            ("void f() { x; }\nint x;", ["1:12: 'x' is not declared"]),
            ("void x;", ["1:6: the variable 'x' cannot have the type void"]),
            ("const x = 1;", ["1:1: the declaration has no type; add 'int'"]),
            ("int int x;", ["1:5: a declaration takes only one type"]),
            ("int const const x = 1;", ["1:11: a declaration takes only one 'const'"]),
            ("const int x;", ["1:11: the constant 'x' has no value"]),
            ("const int x[2];", ["1:11: the array 'x' cannot be constant"]),
            ("int x[2] = 1;", ["1:12: the array 'x' cannot have an initial value"]),
            ("int x[];", ["1:5: the array 'x' has no length"]),
            ("int x[0];", ["1:5: the array 'x' has no length"]),
            ("const int f() {}", ["1:1: the result of a function cannot be constant"]),
            ("void f(void x) {}", ["1:13: the parameter 'x' cannot have the type void"]),
            ("void f(const int x) {}", ["1:18: the parameter 'x' cannot be constant"]),
        ])  # fmt: skip

    def test_returns(self):
        self.check_cases([
            ("int f() { return; }", ["1:11: the function 'f' has to return an integer"]),
            ("void f() { return 1; }", ["1:12: the function 'f' has no result to return"]),
            ("int f(int a[]) { return a; }", ["1:25: expected an integer, not an array"]),
        ])  # fmt: skip

    def test_main(self):
        missing = "1:1: the program has no function 'main'"
        self.assert_errors("int x;", missing)
        self.assert_errors("int main;", missing)
        self.assert_errors("void main(int x) {}", "1:6: 'main' cannot have parameters")

    def assert_warnings(self, source, *warnings, unused=False):
        """Checks that a program is accepted with exactly the given "line:column: message" warnings."""
        status, _, err = minic("--emit=ucode", "-", stdin=source)
        lines = [w for w in messages(err).splitlines() if unused or not w.endswith("is never used")]
        want = [f"<stdin>:{position}: warning: {message}" for position, message in (w.split(": ", 1) for w in warnings)]
        self.assertEqual((status, lines), (0, want), f"source: {source!r}")

    def test_warnings_about_conditions(self):
        message = "the condition is an assignment; use '==' to compare, or add parentheses"
        before = "void main() { int i;\n"
        self.assert_warnings(before + "if (i = 0){} while (i = i - 1){} }", f"2:7: {message}", f"2:23: {message}")
        for source in ("if ((i = 0)){}", "while ((i = read())) ;", "if (i == 0){}", "if (i -= 1){}", "if (!(i = 0)){}"):
            with self.subTest(source):
                self.assert_warnings(before + source + "}")

    def test_warnings_about_statements_without_effect(self):
        before = "int f() { return 1; } int a[2];\nvoid main() { int i;\n"
        message = "this statement has no effect"
        for source, warning in {
            "i;": f"3:1: {message}",
            "1;": f"3:1: {message}",
            "a;": f"3:1: {message}",
            "a[i];": f"3:2: {message}",
            "i + -i;": f"3:3: {message}",
            "i == 1;": f"3:3: {message}; did you mean '='?",
            "if (i) ; else i < 1;": f"3:17: {message}",
        }.items():
            with self.subTest(source):
                self.assert_warnings(before + source + "}", warning)
        self.assert_warnings(before + ";;{} i = 1; i++; --i; i += 1; f(); i && f(); a[f()]; !(i = 2); }")

    def test_warnings_about_unreachable_statements(self):
        message = "this statement is never reached"
        for source, warnings in {
            "return; i = 1; i = 2;": [f"2:9: {message}"],  # only the first one
            "return; -i++; ": [f"2:10: {message}"],
            "{ return; } i = 1;": [f"2:13: {message}"],
            "if (i) return; else return; f();": [f"2:29: {message}"],
            "while (1) { return; i++; } i = 1;": [f"2:21: {message}", f"2:28: {message}"],
            "while (forever){} if (i){}": [f"2:19: {message}"],
            "return; { return; i = 1; }": [f"2:19: {message}", f"2:9: {message}"],
            "return;;": [],
            "if (i) return; i = 1;": [],
            "while (i) return; i = 1;": [],
            "while (never) return; i = 1;": [],
            "while (0) return; i = 1;": [],
        }.items():
            with self.subTest(source):
                before = "const int forever = 1, never = 0; int i; void f() {} void main() {\n"
                self.assert_warnings(before + source + "}", *warnings)

    def test_warnings_about_missing_returns(self):
        warning = "1:5: 'f' can end without a return statement, which makes its result 0"
        for body, warnings in {
            "": [warning],
            "if (n) return 1;": [warning],
            "while (n) return 1;": [warning],
            "if (n) return 1; else { n = 1; }": [warning],
            "return 1;": [],
            "{ { return 1; } }": [],
            "if (n) return 1; else { n = 1; return 2; }": [],
            "if (n) return 1; else if (n) return 2; else return 3;": [],
            "while (1) if (n--) return 1;": [],
        }.items():
            with self.subTest(body):
                self.assert_warnings(f"int f(int n) {{ {body} }} void main() {{}}", *warnings)
        self.assert_warnings("int main() {}")

    def test_warnings_about_unused_names(self):
        main = "\nvoid main() {}"
        for source, warnings in {
            "int a, b[2]; const int c = 1;" + main: [
                "1:5: the variable 'a' is never used",
                "1:8: the variable 'b' is never used",
                "1:24: the constant 'c' is never used",
            ],
            "void f(int x, int p[]) {}" + main: [
                "1:12: the parameter 'x' is never used",
                "1:19: the parameter 'p' is never used",
                "1:6: the function 'f' is never used",
            ],
            "void main() { int a = 1; { int a; a = 2; } }": ["1:19: the variable 'a' is never used"],
            "int x; void main() { int x; x = 1; }": ["1:5: the variable 'x' is never used"],
            "int f(int n) { return f(n - 1); }" + main: ["1:5: the function 'f' is never used"],
            "int a[1]; const int c = 1; void main() { g(a); f(c); } void f(int n) { n = 1; } void g(int p[]) { p[0]++; }": [],
            "int read() { return 1; }" + main: ["1:5: the function 'read' is never used"],
        }.items():
            with self.subTest(source):
                self.assert_warnings(source, *warnings, unused=True)

    def test_warnings_about_certain_errors(self):
        before = "const int zero = 0, two = 2; int a[3]; void f(int p[]) { p[9] = 1; }\nvoid main() { int i;\n"
        division, index = "division by zero", "index {} is outside of the array, which has the length 3"
        for source, warning in {
            "i = i / 0;": "3:7: " + division,
            "i = i % zero;": "3:7: " + division,
            "i /= two - 2;": "3:3: " + division,
            "i %= (zero * 5);": "3:3: " + division,
            "a[3] = 1;": "3:2: " + index.format(3),
            "a[-1]++;": "3:2: " + index.format(-1),
            "f(a); i = a[two + 1];": "3:12: " + index.format(3),
            "a[0] = a[two] = a[two - 1] = i / two;": None,
            "i = i / (i - i); a[i] = 1;": None,
            "i = 0 / 1; { int zero; i = i / zero; }": None,
            "i = i / (2147483647 + 1 + 2147483647 + 1);": None,  # wraps around, which the compiler does not follow
            "i = a[2147483647 * 2 + 2];": None,
        }.items():
            with self.subTest(source):
                self.assert_warnings(before + source + "}", *[warning] if warning else [])
        self.assert_errors("void main() { x[5] = y / 0; }", "1:15: 'x' is not declared", "1:22: 'y' is not declared")

    def test_warnings_about_empty_bodies(self):
        message = "the body of '{}' is empty; remove the ';', or write '{{}}'"
        for source, warning in {
            "if (i) ; i = 1;": "2:8: " + message.format("if"),
            "if (i) i = 1; else ; i = 1;": "2:20: " + message.format("else"),
            "while (i) ; i = 1;": "2:11: " + message.format("while"),
            "if (i) {} while (i) {} if (i) ; else i = 1;": None,
            "while (i--) ; while (read() > 0) ;": None,
        }.items():
            with self.subTest(source):
                self.assert_warnings("void main() { int i;\n" + source + "}", *[warning] if warning else [])

    def test_when_warnings_are_printed(self):
        source = "void main() { 1; }"
        status, out, err = minic("-w", "--emit=ucode", "-", stdin=source)
        self.assertEqual((status, err), (0, ""))
        self.assertEqual(minic("--emit=ucode", "-", stdin=source)[1], out)
        # An error is more important than what it leads to.
        self.assertNotIn("warning", minic("-", stdin="void main() { x; 1; }")[2])
        _, _, err = minic("--emit=ucode", "-", stdin="void main() {" + "1;" * 100 + "}")
        self.assertEqual(len(messages(err).splitlines()), 21)
        self.assertEqual(err.splitlines()[-1], "<stdin>: too many warnings")

    def test_order_and_scopes(self):
        self.assert_valid("void main() { f(1); } int f(int x) { if (x) return g(); return 0; } int g() { return f(0); }")
        self.assert_valid("int x; void f(int f) { int x; { int x; x = f; } } void main() { int main; main = x; }")
        self.assert_valid("int read() { return 1; } int write; void main() { write = read(); }")

    def test_memory_limits(self):
        self.assert_valid("int a[1000000]; void main() { int a[999999]; int b; }")
        self.assert_errors(
            "int a[999999], b, c;\nvoid main() { int a[2147483647]; int b[1000000]; }\nvoid f(int x) { int a[1000000]; }",
            "1:19: no memory left for 'c'; global variables are limited to 1000000 integers",
            "2:19: no memory left for 'a'; the variables of a function are limited to 1000000 integers",
            "3:21: no memory left for 'a'; the variables of a function are limited to 1000000 integers",
        )

    def test_many_declarations(self):
        count = 50_000
        names = [f"int x{i};" for i in range(count)]
        self.assert_valid("".join(names) + "void main() {" + "".join(names) + "}")


if __name__ == "__main__":
    unittest.main()
