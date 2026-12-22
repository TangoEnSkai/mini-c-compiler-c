"""Tests the table generator, and the grammar against the original parsing table."""

import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gentable  # noqa: E402


class OriginalTable:
    """The hand-made parsing table that this project started with.

    parsingTable[state][symbol] is a state to go to, or the negated number of a
    rule to reduce by, or 0 for an error. Symbols are numbered with the tokens
    first, followed by the nonterminals.
    """

    def __init__(self, path):
        self.text = path.read_text()
        self.lhs = self.numbers("leftSymbol")
        self.length = self.numbers("rightLength")
        cells = self.numbers("parsingTable")
        width = int(re.search(r"#define NO_SYMBOLS (\d+)", self.text)[1]) + 1
        self.rows = [cells[i : i + width] for i in range(0, len(cells), width)]

    def numbers(self, name):
        body = re.search(rf"\b{name}\[[^=]*=\s*\{{(.*?)\}};", self.text, re.S)[1]
        body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
        return [int(n) for n in re.findall(r"-?\d+", body)]


class MiniC(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.grammar = gentable.Grammar((ROOT / "grammar" / "minic.gr").read_text())
        cls.automaton = gentable.Automaton(cls.grammar)
        cls.original = OriginalTable(ROOT / "tests" / "original" / "miniC.tbl")

    def test_generated_files_are_current(self):
        header, source = gentable.generate(self.grammar)
        for name, text in (("grammar.h", header), ("grammar.c", source)):
            self.assertTrue((ROOT / "src" / name).read_text() == text, f"src/{name} is stale; run 'make grammar'")

    def test_rules_match_original(self):
        self.assertEqual([len(r.rhs) for r in self.grammar.rules], self.original.length)
        # The original numbers its nonterminals; each number must stand for one name.
        pairs = {(n, r.lhs) for n, r in zip(self.original.lhs, self.grammar.rules)}
        self.assertEqual(len(pairs), len(self.grammar.nonterminals) + 1)
        self.assertEqual(len({n for n, _ in pairs}), len(pairs))

    def test_automaton_matches_original(self):
        """Walks both automata in parallel and compares every table entry."""
        column = {t: i for i, t in enumerate(self.grammar.tokens)}
        column.update({r.lhs: n for n, r in zip(self.original.lhs, self.grammar.rules)})
        accept = -len(self.grammar.rules)

        to_original = {0: 0}
        accept_states = set()
        work = [0]
        while work:
            state = work.pop()
            row = self.original.rows[to_original[state]]
            actions = self.automaton.actions(state)
            for token in self.grammar.tokens:
                kind, n = actions.get(token, ("error", 0))
                cell = row[column[token]]
                with self.subTest(state=state, token=token, action=kind):
                    if kind == "reduce":
                        self.assertEqual(cell, -n)
                    elif kind == "error":
                        self.assertEqual(cell, 0)
                    elif kind == "accept":
                        # The original shifts the end marker, and accepts in the next state.
                        self.assertEqual(set(self.original.rows[cell]), {accept})
                        accept_states.add(cell)
            for symbol, target in self.automaton.goto[state].items():
                cell = row[column[symbol]]
                self.assertGreater(cell, 0)
                if target not in to_original:
                    to_original[target] = cell
                    work.append(target)
                self.assertEqual(to_original[target], cell)

        # Every original state must have been reached exactly once.
        reached = list(to_original.values()) + list(accept_states)
        self.assertEqual(sorted(reached), list(range(len(self.original.rows))))


class Generator(unittest.TestCase):
    def automaton(self, text):
        return gentable.Automaton(gentable.Grammar(text))

    def test_lalr_but_not_slr(self):
        # The standard example of a grammar for which FOLLOW sets are too coarse.
        self.automaton("""
            %token = "="
            %token * "*"
            %token id
            %token END
            s -> l "=" r
            s -> r
            l -> "*" r
            l -> id
            r -> l
        """)

    def test_undeclared_conflict(self):
        text = "%token +\n%token n\n%token END\ne -> e + e\ne -> n\n"
        with self.assertRaisesRegex(gentable.GrammarError, "expected 0 shift/reduce conflicts"):
            self.automaton(text)
        self.automaton("%expect 1\n" + text)

    def test_reduce_reduce_conflict(self):
        with self.assertRaisesRegex(gentable.GrammarError, "reduce/reduce"):
            self.automaton("%token n\n%token END\ns -> a\ns -> b\na -> n\nb -> n\n")

    def test_unknown_symbol(self):
        with self.assertRaisesRegex(gentable.GrammarError, "line 3: unknown symbol m"):
            gentable.Grammar("%token n\n%token END\ns -> n m\n")

    def test_malformed_line(self):
        with self.assertRaisesRegex(gentable.GrammarError, "line 1: cannot parse"):
            gentable.Grammar("s = n\n")


if __name__ == "__main__":
    unittest.main()
