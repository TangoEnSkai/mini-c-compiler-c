#!/usr/bin/env python3
"""Generates LALR(1) parsing tables in C from a grammar file.

usage: gentable.py GRAMMAR OUTPUT.h OUTPUT.c

The format of the grammar file is described in grammar/minic.gr.
"""

import collections
import sys

START = "$start"  # the added rule  $start -> first_symbol END
END = "END"

Rule = collections.namedtuple("Rule", "lhs rhs node")


class GrammarError(Exception):
    pass


class Grammar:
    """The tokens and rules of a grammar. Rule 0 is the added start rule."""

    def __init__(self, text):
        self.tokens = []  # names
        self.spelling = {}  # token name -> text
        self.expected_conflicts = 0
        by_symbol = {}  # how a token is written in the rules -> its name
        lines = []

        for number, line in enumerate(text.splitlines(), 1):
            words = line.split()
            if not words or words[0] == "#":
                continue
            if words[0] == "%token":
                name = words[1]
                self.tokens.append(name)
                symbol = words[2] if len(words) > 2 else name
                by_symbol[symbol] = name
                self.spelling[name] = symbol.strip('"')
            elif words[0] == "%expect":
                self.expected_conflicts = int(words[1])
            elif len(words) > 1 and words[1] == "->":
                node = None
                if "=>" in words:
                    at = words.index("=>")
                    node, words = words[at + 1], words[:at]
                lines.append((number, words[0], words[2:], node))
            else:
                raise GrammarError(f"line {number}: cannot parse {line!r}")

        self.nonterminals = sorted({lhs for _, lhs, _, _ in lines})
        self.rules = [Rule(START, (lines[0][1], END), None)]
        for number, lhs, rhs, node in lines:
            for symbol in rhs:
                if symbol not in by_symbol and symbol not in self.nonterminals:
                    raise GrammarError(f"line {number}: unknown symbol {symbol}")
            self.rules.append(Rule(lhs, tuple(by_symbol.get(s, s) for s in rhs), node))

        self.rules_of = collections.defaultdict(list)
        for i, rule in enumerate(self.rules):
            self.rules_of[rule.lhs].append(i)
        self._find_first_sets()

    def _find_first_sets(self):
        self.first = {t: {t} for t in self.tokens}
        self.first.update({n: set() for n in self.rules_of})
        self.nullable = set()
        changed = True
        while changed:
            changed = False
            for lhs, rhs, _ in self.rules:
                size = len(self.first[lhs]), len(self.nullable)
                first, nullable = self.first_of(rhs)
                self.first[lhs] |= first
                if nullable:
                    self.nullable.add(lhs)
                changed |= size != (len(self.first[lhs]), len(self.nullable))

    def first_of(self, symbols):
        """Returns the tokens that symbols can start with, and whether they can be empty."""
        first = set()
        for symbol in symbols:
            first |= self.first[symbol]
            if symbol not in self.nullable:
                return first, False
        return first, True


class Automaton:
    """The LALR(1) automaton of a grammar.

    An item is a pair (rule number, position in the right side). A state is
    identified by its kernel: the items that are not at the start of a rule.
    """

    def __init__(self, grammar):
        self.grammar = grammar
        self._build_states()
        self._find_lookaheads()
        self._find_reductions()

    def next_symbol(self, item):
        rule, dot = item
        rhs = self.grammar.rules[rule].rhs
        return rhs[dot] if dot < len(rhs) else None

    def _build_states(self):
        g = self.grammar
        start = frozenset({(0, 0)})
        self.kernels = [start]
        self.goto = []  # per state: symbol -> state
        numbers = {start: 0}
        order = {s: i for i, s in enumerate(g.tokens + g.nonterminals)}
        for kernel in self.kernels:  # grows while iterating
            targets = collections.defaultdict(set)
            items = list(kernel)
            seen = set(items)
            for item in items:  # grows while iterating
                symbol = self.next_symbol(item)
                if symbol is None or item == (0, 1):  # the end of the input is not shifted
                    continue
                targets[symbol].add((item[0], item[1] + 1))
                for rule in g.rules_of.get(symbol, ()):
                    if (rule, 0) not in seen:
                        seen.add((rule, 0))
                        items.append((rule, 0))
            row = {}
            for symbol in sorted(targets, key=order.get):
                target = frozenset(targets[symbol])
                if target not in numbers:
                    numbers[target] = len(self.kernels)
                    self.kernels.append(target)
                row[symbol] = numbers[target]
            self.goto.append(row)

    def closure(self, items):
        """Closes a dict of items with their lookahead sets, in place."""
        g = self.grammar
        work = list(items)
        while work:
            item = work.pop()
            symbol = self.next_symbol(item)
            if symbol not in g.rules_of:
                continue
            rule, dot = item
            first, nullable = g.first_of(g.rules[rule].rhs[dot + 1 :])
            lookaheads = first | items[item] if nullable else first
            for r in g.rules_of[symbol]:
                if (r, 0) not in items or not lookaheads <= items[r, 0]:
                    items.setdefault((r, 0), set()).update(lookaheads)
                    work.append((r, 0))
        return items

    def _find_lookaheads(self):
        """Computes the lookahead tokens of every kernel item.

        A marker that is not a token stands for the unknown lookaheads of one
        kernel item at a time. Where it shows up after closing the item, its
        lookaheads propagate to the next state; the tokens found next to it are
        generated there. (Dragon Book, algorithms 4.62 and 4.63)
        """
        marker = "#"
        self.lookaheads = [{item: set() for item in kernel} for kernel in self.kernels]
        propagates = collections.defaultdict(list)
        for state, kernel in enumerate(self.kernels):
            for source in kernel:
                for item, found in self.closure({source: {marker}}).items():
                    symbol = self.next_symbol(item)
                    if symbol not in self.goto[state]:
                        continue
                    target = self.goto[state][symbol], (item[0], item[1] + 1)
                    self.lookaheads[target[0]][target[1]] |= found - {marker}
                    if marker in found:
                        propagates[state, source].append(target)

        work = [(s, i) for s, items in enumerate(self.lookaheads) for i in items]
        while work:
            state, item = work.pop()
            for to_state, to_item in propagates[state, item]:
                known = self.lookaheads[to_state][to_item]
                if not self.lookaheads[state][item] <= known:
                    known |= self.lookaheads[state][item]
                    work.append((to_state, to_item))

    def _find_reductions(self):
        """Computes, per state, which token makes which rule reduce."""
        g = self.grammar
        self.reduce = []
        self.conflicts = []  # shift/reduce, resolved by shifting
        for state, kernel in enumerate(self.kernels):
            items = self.closure({i: set(self.lookaheads[state][i]) for i in kernel})
            row = {}
            for (rule, dot), lookaheads in sorted(items.items()):
                if dot < len(g.rules[rule].rhs) or rule == 0:
                    continue
                for token in lookaheads:
                    if token in self.goto[state]:
                        self.conflicts.append((state, token, rule))
                    elif token in row:
                        raise GrammarError(f"reduce/reduce conflict on {token}: rules {row[token]} and {rule}")
                    else:
                        row[token] = rule
            self.reduce.append(row)
        if len(self.conflicts) != g.expected_conflicts:
            raise GrammarError(f"expected {g.expected_conflicts} shift/reduce conflicts, found {self.conflicts}")

    def actions(self, state):
        """Returns the parsing action per token: ('shift', state), ('reduce', rule) or ('accept', 0)."""
        actions = {}
        for token in self.grammar.tokens:
            if token == END and (0, 1) in self.kernels[state]:
                actions[token] = ("accept", 0)
            elif token in self.goto[state]:
                actions[token] = ("shift", self.goto[state][token])
            elif token in self.reduce[state]:
                actions[token] = ("reduce", self.reduce[state][token])
        return actions


def c_array(values, indent="    "):
    text = ", ".join(str(v) for v in values)
    lines = []
    while len(text) > 100:
        cut = text.rfind(", ", 0, 100) + 1
        lines.append(text[:cut])
        text = text[cut + 1 :]
    return ("\n" + indent).join(lines + [text])


def generate(grammar):
    """Returns the header and the C file."""
    g, a = grammar, Automaton(grammar)
    nodes = ["IDENT", "NUMBER"]
    for rule in g.rules:
        if rule.node and rule.node not in nodes:
            nodes.append(rule.node)
    comment = "/* Generated from grammar/minic.gr by tools/gentable.py. Do not edit. */\n"

    def enum(name, prefix, items, count):
        body = "".join(f"    {prefix}{i.upper()},\n" for i in items)
        return f"typedef enum {{\n{body}    {count}\n}} {name};\n"

    header = "\n".join([
        comment,
        "#ifndef GRAMMAR_H\n#define GRAMMAR_H\n\n#include <stdint.h>\n",
        enum("TokenKind", "TOK_", g.tokens, "TOKEN_COUNT"),
        enum("Nonterminal", "NT_", g.nonterminals, "NONTERMINAL_COUNT"),
        enum("NodeKind", "NODE_", nodes, "NODE_KIND_COUNT"),
        f"enum {{ RULE_COUNT = {len(g.rules)}, STATE_COUNT = {len(a.kernels)} }};\n",
        "/* A grammar rule. node is the NodeKind to build, or -1. */",
        "typedef struct {\n    int16_t lhs, length, node;\n    const char *text;\n} Rule;\n",
        "/* parse_action holds, per state and token: a state to shift to, if positive; the",
        " * negated number of a rule to reduce by, if negative; ACTION_ACCEPT; or 0 for an",
        " * error. parse_goto holds the next state per nonterminal, or 0. State 0 is the",
        " * initial state, which is never the target of a transition. */",
        "enum { ACTION_ACCEPT = INT16_MAX };\n",
        "extern const char *const token_spelling[TOKEN_COUNT];",
        "extern const char *const node_name[NODE_KIND_COUNT];",
        "extern const Rule rules[RULE_COUNT];",
        "extern const int16_t parse_action[STATE_COUNT][TOKEN_COUNT];",
        "extern const int16_t parse_goto[STATE_COUNT][NONTERMINAL_COUNT];\n",
        "#endif\n",
    ])

    out = [comment, '#include "grammar.h"\n']

    def strings(name, count, values):
        body = "".join(f'    "{v}",\n' for v in values)
        out.append(f"const char *const {name}[{count}] = {{\n{body}}};\n")

    strings("token_spelling", "TOKEN_COUNT", [g.spelling[t] for t in g.tokens])
    strings("node_name", "NODE_KIND_COUNT", nodes)

    out.append("const Rule rules[RULE_COUNT] = {")
    for i, (lhs, rhs, node) in enumerate(g.rules):
        nt = f"NT_{lhs.upper()}" if i else "-1"
        right = " ".join(g.spelling.get(s, s) for s in rhs) or "(empty)"
        out.append(f'    {{{nt}, {len(rhs)}, {f"NODE_{node}" if node else -1}, "{lhs} -> {right}"}},')
    out.append("};\n")

    def table(name, count, rows):
        out.append(f"const int16_t {name}[STATE_COUNT][{count}] = {{")
        out.extend(f"    {{{c_array(row, '     ')}}}," for row in rows)
        out.append("};\n")

    def encode(action):
        kind, n = action
        return {"shift": n, "reduce": -n, "accept": "ACTION_ACCEPT", "error": 0}[kind]

    rows = [a.actions(s) for s in range(len(a.kernels))]
    table("parse_action", "TOKEN_COUNT", [[encode(r.get(t, ("error", 0))) for t in g.tokens] for r in rows])
    table("parse_goto", "NONTERMINAL_COUNT", [[r.get(n, 0) for n in g.nonterminals] for r in a.goto])
    return header, "\n".join(out).rstrip("\n") + "\n"


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__.strip())
    try:
        with open(sys.argv[1], encoding="utf-8") as f:
            outputs = generate(Grammar(f.read()))
    except GrammarError as e:
        sys.exit(f"{sys.argv[1]}: {e}")
    for path, text in zip(sys.argv[2:], outputs):
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)


if __name__ == "__main__":
    main()
