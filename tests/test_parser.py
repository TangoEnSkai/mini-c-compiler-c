import re
import unittest

from minic import ROOT, TestCase, messages, minic


def nested(ast):
    """Turns the printed syntax tree into nested lists: a leaf is its text, a node is [kind, sons...]."""
    root = []
    path = [root]
    for line in ast.splitlines():
        depth = (len(line) - len(line.lstrip())) // 3
        what, name = line.strip().split(": ")
        del path[depth + 1 :]
        if what == "Terminal":
            path[-1].append(name)
        else:
            path[-1].append([name])
            path.append(path[-1][-1])
    return root[0]


class Golden(TestCase):
    """Output recorded from the original parser.

    The rules are unchanged. The trees differ in their indentation, in a
    misspelled node name, and in the ACTUAL_PARAM nodes, which the original lost
    because it numbered them 0, its value for "no node".
    """

    def test_samples(self):
        for name in ("armstrong.mc", "perfect.mc"):
            sample, golden = ROOT / "samples" / name, ROOT / "tests" / "golden" / name
            with self.subTest(sample.name, output="ast"):
                self.assertEqual(minic("--emit=ast", sample), (0, golden.with_suffix(".ast").read_text(), ""))
            with self.subTest(sample.name, output="rules"):
                status, out, err = minic("--emit=rules", sample)
                self.assertEqual((status, err), (0, ""))
                rules = "".join(line.split()[0] + "\n" for line in out.splitlines())
                self.assertEqual(rules, golden.with_suffix(".rules").read_text())


class Trees(TestCase):
    def parse(self, source):
        status, out, err = minic("--emit=ast", "-", stdin=source)
        self.assertEqual((status, err), (0, ""), f"source: {source!r}")
        return nested(out)

    def statement(self, source):
        program = self.parse("void f(){" + source + "}")
        return program[1][2][2][1]

    def expression(self, source):
        return self.statement(source + ";")[1]

    def test_expressions(self):
        cases = {
            "a - b - c": ["SUB", ["SUB", "a", "b"], "c"],
            "a + b * c": ["ADD", "a", ["MUL", "b", "c"]],
            "(a + b) * c": ["MUL", ["ADD", "a", "b"], "c"],
            "a = b = c": ["ASSIGN_OP", "a", ["ASSIGN_OP", "b", "c"]],
            "a += b": ["ADD_ASSIGN", "a", "b"],
            "a || b && c == d < e": ["LOGICAL_OR", "a", ["LOGICAL_AND", "b", ["EQ", "c", ["LT", "d", "e"]]]],
            "-a * !b": ["MUL", ["UNARY_MINUS", "a"], ["LOGICAL_NOT", "b"]],
            "-a++": ["UNARY_MINUS", ["POST_INC", "a"]],
            "++a[1]": ["PRE_INC", ["INDEX", "a", "1"]],
            "f()": ["CALL", "f"],
            "f(a, b + 1)": ["CALL", "f", ["ACTUAL_PARAM", "a", ["ADD", "b", "1"]]],
        }
        for source, tree in cases.items():
            with self.subTest(source):
                self.assertEqual(self.expression(source), tree)

    def test_statements(self):
        x, y = (["EXP_ST", name] for name in "xy")
        cases = {
            ";": ["EXP_ST"],
            "{}": ["COMPOUND_ST", ["DCL_LIST"]],
            "return;": ["RETURN_ST"],
            "return 1;": ["RETURN_ST", "1"],
            "while (a) x;": ["WHILE_ST", "a", x],
            "if (a) x;": ["IF_ST", "a", x],
            "if (a) x; else y;": ["IF_ELSE_ST", "a", x, y],
            "if (a) if (b) x; else y;": ["IF_ST", "a", ["IF_ELSE_ST", "b", x, y]],
        }
        for source, tree in cases.items():
            with self.subTest(source):
                self.assertEqual(self.statement(source), tree)

    def test_declarations(self):
        spec = ["DCL_SPEC", ["INT_NODE"]]
        self.assertEqual(
            self.parse("int a, b = 1, c[3]; const int d = 2; int f(int x, int y[]) {}"),
            ["PROGRAM",
             ["DCL", spec, ["DCL_ITEM", ["SIMPLE_VAR", "a"]], ["DCL_ITEM", ["SIMPLE_VAR", "b"], "1"],
              ["DCL_ITEM", ["ARRAY_VAR", "c", "3"]]],
             ["DCL", ["DCL_SPEC", ["CONST_NODE"], ["INT_NODE"]], ["DCL_ITEM", ["SIMPLE_VAR", "d"], "2"]],
             ["FUNC_DEF",
              ["FUNC_HEAD", spec, "f",
               ["FORMAL_PARA", ["PARAM_DCL", spec, ["SIMPLE_VAR", "x"]], ["PARAM_DCL", spec, ["ARRAY_VAR", "y"]]]],
              ["COMPOUND_ST", ["DCL_LIST"]]]],
        )  # fmt: skip

    def test_long_lists(self):
        # The original parser walked the whole list for every statement it added.
        count = 100_000
        self.assertEqual(len(self.parse("int x;" * count)), 1 + count)
        self.assertEqual(len(self.parse("void f(){" + "x;" * count + "}")[1][2][2]), 1 + count)

    def test_empty_rules_at_every_stack_height(self):
        # Reducing an empty rule must not read the stack entry behind the last one.
        # Every block adds two entries; the statement in front makes their number even.
        for first in ("", ";"):
            source = "void f(){" + first + "{" * 100 + "}" * 101
            self.assertEqual(minic("--emit=ast", "-", stdin=source)[::2], (0, ""))


class SyntaxErrors(TestCase):
    def test_messages(self):
        cases = {
            "": "1:1: unexpected end of file, expected 'const', 'int' or 'void'",
            "int": "1:4: unexpected end of file",
            "int f(": "1:7: unexpected end of file",
            "int a": "1:6: unexpected end of file",
            "int a = ;": "1:9: unexpected ';', expected a number",
            "int a[1;": "1:8: unexpected ';', expected ']'",
            "int a[1] b;": "1:10: unexpected 'b', expected ',', ';' or '='",
            "void f() 1": "1:10: unexpected '1', expected '{'",
            "void f(){ if x; }": "1:14: unexpected 'x', expected '('",
            "void f(){ x = 1 }": "1:16: expected ';' after '1'",
            "void f(){ x; int y; }": "1:14: unexpected 'int'; the declarations of a block come before its statements",
        }
        for source, error in cases.items():
            with self.subTest(source):
                self.assert_errors(source, error, args=["--emit=ast"])

    def test_one_error_per_mistake(self):
        self.assert_errors(
            "int 1;\n"  # skips the declaration
            "void f() {\n"
            "  x = = 1;\n"  # skips the statement
            "  if (a b) { x; y; }\n"  # skips the block
            "  if (a) x y; else { z; }\n"  # skips the else branch as well
            "  while (a) { x }\n"  # stops at the closing brace of the block
            "  y;\n"
            "}\n"
            "int g(int) { return 1; }\n"  # skips the function
            "int +;\n",
            "1:5: unexpected '1'",
            "3:7: unexpected '='",
            "4:9: unexpected 'b'",
            "5:12: unexpected 'y'",
            "6:16: expected ';' after 'x'",
            "9:10: unexpected ')'",
            "10:5: unexpected '+'",
        )

    def test_missing_semicolon(self):
        # The parser continues as if it was there, so the next mistake is found as well.
        self.assert_errors(
            "int a\nint b[2]\nvoid f() {\n  int x\n  int y = 1\n  x = b[0]\n\n  x = 2 // comment\n  { f() }\n"
            "  if (x) y else return\n  while (x) x-- }\nint c = ;",
            "1:6: expected ';' after 'a'",
            "2:9: expected ';' after ']'",
            "4:8: expected ';' after 'x'",
            "5:12: expected ';' after '1'",
            "6:11: expected ';' after ']'",
            "8:8: expected ';' after '2'",
            "9:8: expected ';' after ')'",
            "10:11: expected ';' after 'y'",
            "10:23: expected ';' after 'return'",
            "11:16: expected ';' after '--'",
            "12:9: unexpected ';', expected a number",
        )

    def test_other_mistakes_are_not_a_missing_semicolon(self):
        for source, error in {
            "x\n)": "2:1: unexpected ')', expected ';'",
            "x y;": "1:3: unexpected 'y'",
            "(x\ny);": "2:1: unexpected 'y'",
        }.items():
            with self.subTest(source):
                self.assert_errors("void f(){\n" + source + "}", f"{int(error[0]) + 1}{error[1:]}")

    def test_missing_brace(self):
        for blocks in range(1, 8):
            with self.subTest(blocks):
                source = "void f() {" + "if (1) {" * (blocks - 1) + " f();\nint g(int x) { x = ; }"
                self.assert_errors(source, "2:1: expected '}' before the next function", "2:20: unexpected ';'")
        self.assert_errors("void f() { f();\n", "2:1: unexpected end of file; a '}' is missing")

    def test_missing_features(self):
        self.assert_errors(
            "#include <stdio.h>\n"
            "struct p { int x; };\n"
            "char c;\n"
            "void f() {\n"
            "  for (int i = 0; i < 3; i++) f();\n"
            "  for (;;) { f(); }\n"
            "  do { f(); } while (1);\n"
            "  switch (1) { case 'a': f(); }\n"
            "  break 1;\n"
            "}\n"
            "int x = ;",
            "1:1: Mini-C has no preprocessor",
            "2:1: Mini-C has no 'struct'",
            "3:1: Mini-C has no 'char'",
            "5:3: Mini-C has no 'for'",
            "6:3: Mini-C has no 'for'",
            "7:3: Mini-C has no 'do'",
            "8:3: Mini-C has no 'switch'",
            "9:3: Mini-C has no 'break'",
            "11:9: unexpected ';', expected a number",
        )
        # They are still names that a program can use.
        self.assertEqual(minic("-", stdin="void main() { int for; for = 1; write(for); }"), (0, "1\n", ""))

    def test_initial_values(self):
        for value in ("-1", "a", "(1)", "{1}"):
            with self.subTest(value):
                token = re.match(r"\w+|.", value)[0]
                self.assert_errors(
                    f"int x = {value};", f"1:9: unexpected '{token}'; an initial value has to be a number without a sign")

    def test_number_of_errors_is_limited(self):
        status, _, err = minic("-", stdin="int 1;\n" * 1000)
        self.assertEqual(status, 1)
        self.assertEqual(len(messages(err).splitlines()), 21)
        self.assertEqual(err.splitlines()[-1], "<stdin>: too many errors")

    def test_deep_nesting(self):
        # The original parser wrote past the end of its stacks at about 85 parentheses.
        def nest(before, middle, after, count):
            status, _, err = minic("--emit=ast", "-", stdin="void f(){" + before * count + middle + after * count + ";}")
            return status, err

        shapes = [("-", "1", ""), ("1+", "1", ""), ("a=", "1", ""), ("a[", "1", "]"), ("f(", "1", ")"),
                  ("{", "", "}"), ("if(1)", "", ""), ("while(1){", "", "}"), ("if(1);else ", "", "")]  # fmt: skip
        for before, middle, after in shapes:
            with self.subTest(before):
                self.assertEqual(nest(before, middle, after, 200), (0, ""))
                status, err = nest(before, middle, after, 20_000)
                self.assertEqual(status, 1)
                self.assertIn("program is nested too deeply", err)

        # Parentheses leave no trace in the tree.
        self.assertEqual(nest("(", "1", ")", 100_000), (0, ""))


if __name__ == "__main__":
    unittest.main()
