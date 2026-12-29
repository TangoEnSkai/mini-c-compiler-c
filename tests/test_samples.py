"""Compares the sample programs with Python functions that solve the same problems.

Where possible, the function uses a different method than the sample, for example
the definition of a determinant instead of an elimination.
"""

import itertools
import math
import random
import unittest

from minic import SAMPLES, TestCase, minic

INT_MAX = 2**31 - 1
RANDOM = random.Random(1)


def numbers(low, high, count):
    return [RANDOM.randint(low, high) for _ in range(count)]


def is_prime(n):
    return n > 1 and all(n % d for d in range(2, math.isqrt(n) + 1))


# ---- Numbers ----


def armstrong():
    return [n for n in range(100, 1000) if n == sum(int(digit) ** 3 for digit in str(n))]


def perfect():
    return [n for n in range(2, 501) if n == sum(d for d in range(1, n) if n % d == 0)]


def factors(n):
    """Tries primes only, in descending order."""
    found = [d for d in range(1, math.isqrt(n) + 1) if n % d == 0]
    primes = [d for d in {*found, *(n // d for d in found)} if is_prime(d)]
    result = []
    for p in sorted(primes, reverse=True):
        while n % p == 0:
            result.append(p)
            n //= p
    return result[::-1]


def remainders(_, *pairs):
    systems = list(zip(pairs[::2], pairs[1::2]))
    product = math.prod(modulus for _, modulus in systems)
    return [next(x for x in range(product) if all(x % m == r % m for r, m in systems))]


def pythagoras():
    """Tries all sides. The sample writes the odd side first, and has its own order."""
    sides = range(1, 51)
    return sorted((a, b, c) for a in sides for b in sides for c in sides
                  if a * a + b * b == c * c and math.gcd(a, b) == 1 and a % 2)  # fmt: skip


def collatz():
    def steps(n):
        return 0 if n == 1 else 1 + steps(n // 2 if n % 2 == 0 else 3 * n + 1)

    best = max(range(1, 10000), key=steps)
    return [best, steps(best)]


def kaprekar(n):
    result = [n]
    while True:
        digits = "".join(sorted(f"{n:04}"))
        following = int(digits[::-1]) - int(digits)
        if following == n:
            return result
        n = following
        result.append(n)


# ---- Sequences and counting ----


def fibonacci(n):
    a, b = 0, 1
    for _ in range(n):
        a, b = b, a + b
    return [a]


def partitions(n):
    """Counts the sums by adding one size of summand after the other."""
    ways = [1] + [0] * n
    for size in range(1, n + 1):
        for total in range(size, n + 1):
            ways[total] += ways[total - size]
    return [ways[n]]


def josephus(n, k):
    people = list(range(1, n + 1))
    at = 0
    while len(people) > 1:
        at = (at + k - 1) % len(people)
        del people[at]
    return people


# ---- Geometry, analysis and matrices ----


def pi():
    """Machin's formula: pi = 16 arctan(1/5) - 4 arctan(1/239)."""

    def arctan(x, one):
        return sum((-1) ** k * one // ((2 * k + 1) * x ** (2 * k + 1)) for k in range(100))

    one = 10**70
    digits = str(16 * arctan(5, one) - 4 * arctan(239, one))
    return [int(digits[i : i + 4]) for i in range(0, 52, 4)]


def circle(r):
    return [sum(x * x + y * y <= r * r for x in range(-r, r + 1) for y in range(-r, r + 1))]


def determinant(n, *elements):
    """The definition of the determinant: a sum over all permutations."""
    total = 0
    for columns in itertools.permutations(range(n)):
        inversions = sum(a > b for a, b in itertools.combinations(columns, 2))
        total += (-1) ** inversions * math.prod(elements[row * n + column] for row, column in enumerate(columns))
    return [total]


def magic(n):
    """Goes up and to the right from the middle of the first row, or down if the cell is taken."""
    square = {}
    row, column = 0, n // 2
    for number in range(1, n * n + 1):
        square[row, column] = number
        following = (row - 1) % n, (column + 1) % n
        row, column = ((row + 1) % n, column) if following in square else following
    lines = [[square[r, c] for c in range(n)] for r in range(n)]
    diagonals = [[square[i, i] for i in range(n)], [square[i, n - 1 - i] for i in range(n)]]
    assert {sum(line) for line in [*lines, *zip(*lines), *diagonals]} == {n * (n * n + 1) // 2}
    return sum(lines, [])


# ---- Algorithms ----


def queens():
    return [sum(len({r + c for r, c in enumerate(p)}) == len({r - c for r, c in enumerate(p)}) == 8
                for p in itertools.permutations(range(8)))]  # fmt: skip


def hanoi(disks):
    """Derives each move from the bits of its number."""
    moves = [((m & (m - 1)) % 3, ((m | (m - 1)) + 1) % 3) for m in range(1, 2**disks)]
    if not moves:
        return []
    goal = moves[-1][1]
    pegs = {0: 1, goal: 3, 3 - goal: 2}
    return [10 * pegs[a] + pegs[b] for a, b in moves]


def search(_, *rest):
    *items, wanted = rest
    return [items.index(wanted) if wanted in items else -1]


def dijkstra(places, _, *roads):
    """The algorithm of Floyd and Warshall."""
    infinite = float("inf")
    distance = {(a, b): 0 if a == b else infinite for a in range(places) for b in range(places)}
    for a, b, length in zip(roads[::3], roads[1::3], roads[2::3]):
        distance[a, b] = distance[b, a] = length
    for via, a, b in itertools.product(range(places), repeat=3):
        distance[a, b] = min(distance[a, b], distance[a, via] + distance[via, b])
    return [-1 if distance[0, b] == infinite else distance[0, b] for b in range(places)]


def knapsack(capacity, _, *items):
    """Tries all sets of items."""
    pairs = list(zip(items[::2], items[1::2]))
    sets = itertools.chain.from_iterable(itertools.combinations(pairs, k) for k in range(len(pairs) + 1))
    return [max(sum(value for _, value in chosen) for chosen in sets if sum(weight for weight, _ in chosen) <= capacity)]


def sorted_numbers(_, *rest):
    return sorted(rest)


# ---- Inputs ----


def random_roads():
    places = RANDOM.randint(1, 9)
    pairs = [pair for pair in itertools.combinations(range(places), 2) if RANDOM.random() < 0.35]
    return places, len(pairs), *(n for a, b in pairs for n in (a, b, RANDOM.randint(1, 50)))


def random_search():
    items = sorted(set(numbers(-50, 50, RANDOM.randint(0, 40))))
    return len(items), *items, RANDOM.randint(-50, 50)


def with_count(low, high, count):
    return count, *numbers(low, high, count)


LISTS = [(0,), (1, 5), (2, 2, 1), with_count(-9, 9, 100), with_count(-INT_MAX, INT_MAX, 57)]
LISTS += [with_count(-99, 99, count) for count in (3, 3, 4, 5, 6, 7, 8, 9)]  # the ends of a heap matter most when it is small
DIGITS = [1, 10, 495, 1000, 1111, 2111, 3524, 6174, 9998, 9999, *numbers(1000, 9999, 5)]

# For each sample: its input for several runs, and the function that returns its output.
CASES = {
    "armstrong": ([()], armstrong),
    "catalan": ([()], lambda: [math.comb(2 * n, n) // (n + 1) for n in range(20)]),
    "circle": ([(0,), (1,), (2,), (5,), (25,), (100,)], circle),
    "collatz": ([()], collatz),
    "determinant": ([(n, *numbers(-9, 9, n * n)) for n in (1, 2, 2, 3, 3, 4, 5, 6)]
                    + [(n, *numbers(0, 1, n * n)) for n in (2, 3, 3, 4, 4, 5, 5, 6)] + [(2, 0, 1, 1, 0)], determinant),
    "dijkstra": ([random_roads() for _ in range(12)], dijkstra),
    "factors": ([(n,) for n in (1, 2, 4, 97, 360, 2**30, 46337**2, 46337 * 46327, INT_MAX, INT_MAX - 1)], factors),
    "fibonacci": ([(n,) for n in (0, 1, 2, 3, 10, 31, 45, 46)], fibonacci),
    "gcd": ([(12, 18), (18, 12), (7, 5), (1, 1), (INT_MAX, 1), *zip(numbers(1, 40000, 5), numbers(1, 40000, 5))],
            lambda a, b: [math.gcd(a, b), a * b // math.gcd(a, b)]),
    "hanoi": ([(n,) for n in (0, 1, 2, 3, 4, 7)], hanoi),
    "heapsort": (LISTS, sorted_numbers),
    "josephus": ([(1, 1), (1, 9), (5, 1), (5, 2), (41, 3), (100, 7), (6, 50)], josephus),
    "kaprekar": ([(n,) for n in DIGITS], kaprekar),
    "knapsack": ([(RANDOM.randint(0, 60), n, *numbers(1, 30, 2 * n)) for n in range(9)], knapsack),
    "magic": ([(1,), (3,), (5,), (7,), (15,)], magic),
    "partitions": ([(n,) for n in (0, 1, 2, 5, 12, 50, 100, 121)], partitions),
    "pascal": ([(n,) for n in (0, 1, 2, 5, 33)], lambda n: [math.comb(n, k) for k in range(n + 1)]),
    "perfect": ([()], perfect),
    "pi": ([()], pi),
    "power": ([(2, 100, 101), (0, 0, 7), (5, 0, 1), (7, 1, 5), (46340, INT_MAX, 46341), (INT_MAX, 12345, 40000)],
              lambda base, exponent, modulus: [pow(base, exponent, modulus)]),
    "primes": ([()], lambda: [n for n in range(101) if is_prime(n)]),
    "pythagoras": ([()], pythagoras),
    "queens": ([()], queens),
    "remainders": ([(0,), (1, 5, 7), (1, 9, 7), (3, 2, 3, 3, 5, 2, 7), (3, 1, 4, 0, 9, 24, 25), (2, 0, 1, 5, 6)], remainders),
    "search": ([(0, 5), (1, 5, 5), (3, 1, 3, 5, 5), *(random_search() for _ in range(10))], search),
    "sort": (LISTS, sorted_numbers),
    "sqrt": ([(n,) for n in (0, 1, 2, 3, 4, 8, 9, 2 * 10**8, 46340**2 - 1, 46340**2, INT_MAX, *numbers(0, INT_MAX, 5))],
             lambda n: [math.isqrt(n)]),
    "totient": ([(n,) for n in (1, 2, 9, 12, 97, 360, 1024, 9973, *numbers(1, 20000, 4))],
                lambda n: [sum(math.gcd(n, k) == 1 for k in range(1, n + 1))]),
}  # fmt: skip


class Samples(TestCase):
    options = []

    def output(self, name, arguments=()):
        [sample] = [s for s in SAMPLES if s.stem == name]
        status, out, err = minic(*self.options, sample, stdin=" ".join(map(str, arguments)))
        self.assertEqual((status, err), (0, ""))
        return [int(line) for line in out.splitlines()]

    def test_output(self):
        for name, (runs, solve) in CASES.items():
            for arguments in runs:
                with self.subTest(name, arguments=arguments):
                    out = self.output(name, arguments)
                    if name == "pythagoras":
                        out = sorted(zip(out[::3], out[1::3], out[2::3]))
                    self.assertEqual(out, solve(*arguments))

    def test_sudoku(self):
        puzzle = "530070000 600195000 098000060 800060003 400803001 700020006 060000280 000419005 000080079".split()
        solution = "".join(f"{n:09}" for n in self.output("sudoku", puzzle))
        for given, digit in zip("".join(puzzle), solution, strict=True):
            self.assertIn(given, ("0", digit))
        rows = [set(range(9 * i, 9 * i + 9)) for i in range(9)]
        columns = [set(range(i, 81, 9)) for i in range(9)]
        boxes = [{27 * (i // 3) + 3 * (i % 3) + 9 * r + c for r in range(3) for c in range(3)} for i in range(9)]
        for cells in rows + columns + boxes:
            self.assertEqual({solution[cell] for cell in cells}, set("123456789"))
        # The first cell would have to be 9, which is already in its box.
        self.assertEqual(self.output("sudoku", ["012345678", "900000000"] + ["0"] * 7), [0])

    def test_every_sample_is_tested(self):
        self.assertEqual(sorted([*CASES, "sudoku"]), [sample.stem for sample in SAMPLES])


class SamplesOptimized(Samples):
    options = ["-O"]


if __name__ == "__main__":
    unittest.main()
