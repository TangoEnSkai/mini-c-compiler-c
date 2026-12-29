# Sample programs

Every program in this directory solves one small problem. Most of them are from mathematics, because Mini-C only knows integers. The others show well-known algorithms.

Build the compiler with `make`, and run a sample from the main directory. Programs that need numbers read them from the standard input:

```console
$ echo 12 18 | ./minic samples/gcd.mc
6
36
```

A program writes one number per line. The examples below use `xargs` to put them into one line.

| Number theory | Problem | Input |
|---|---|---|
| [gcd.mc](gcd.mc) | [Greatest common divisor](#greatest-common-divisor) | two numbers |
| [primes.mc](primes.mc) | [Prime numbers](#prime-numbers) up to 100 | |
| [factors.mc](factors.mc) | [Prime factors](#prime-factors) of a number | the number |
| [totient.mc](totient.mc) | [Totient function](#totient-function) of Euler | a number |
| [power.mc](power.mc) | [Modular power](#modular-power) | base, exponent, modulus |
| [remainders.mc](remainders.mc) | [Chinese remainder theorem](#chinese-remainder-theorem) | how many congruences, then the remainder and the modulus of each |
| [pythagoras.mc](pythagoras.mc) | [Pythagorean triples](#pythagorean-triples) up to 50 | |
| [collatz.mc](collatz.mc) | [Collatz conjecture](#collatz-conjecture): the longest way to 1 | |
| [armstrong.mc](armstrong.mc) | [Armstrong numbers](#armstrong-numbers) with three digits | |
| [perfect.mc](perfect.mc) | [Perfect numbers](#perfect-numbers) up to 500 | |
| [kaprekar.mc](kaprekar.mc) | [Kaprekar routine](#kaprekar-routine) | a number with four digits |

| Sequences and counting | Problem | Input |
|---|---|---|
| [fibonacci.mc](fibonacci.mc) | [Fibonacci numbers](#fibonacci-numbers) | the position in the sequence, up to 46 |
| [pascal.mc](pascal.mc) | [Binomial coefficients](#binomial-coefficients): a row of Pascal's triangle | the row, up to 33 |
| [catalan.mc](catalan.mc) | [Catalan numbers](#catalan-numbers) | |
| [partitions.mc](partitions.mc) | [Partitions](#partitions) of a number | the number, up to 121 |
| [josephus.mc](josephus.mc) | [Josephus problem](#josephus-problem) | the number of people, and the step |

| Roots, geometry and matrices | Problem | Input |
|---|---|---|
| [sqrt.mc](sqrt.mc) | [Square root](#square-root), rounded down | a number |
| [pi.mc](pi.mc) | [Digits of pi](#digits-of-pi) | |
| [circle.mc](circle.mc) | [Points in a circle](#points-in-a-circle) | the radius, up to 26000 |
| [determinant.mc](determinant.mc) | [Determinant](#determinant) of a matrix | the number of rows, up to 10, then the elements |
| [magic.mc](magic.mc) | [Magic squares](#magic-squares) | the number of rows, which must be odd |

| Algorithms | Problem | Input |
|---|---|---|
| [sort.mc](sort.mc) | [Insertion sort](#insertion-sort) | how many numbers, up to 100, then the numbers |
| [heapsort.mc](heapsort.mc) | [Heapsort](#heapsort) | the same |
| [search.mc](search.mc) | [Binary search](#binary-search) | the same in ascending order, then the wanted number |
| [dijkstra.mc](dijkstra.mc) | [Shortest paths](#shortest-paths) | the number of places, up to 20, and of roads, then two places and the length for each road |
| [knapsack.mc](knapsack.mc) | [Knapsack problem](#knapsack-problem) | the capacity, up to 1000, and the number of items, then the weight and the value of each |
| [hanoi.mc](hanoi.mc) | [Towers of Hanoi](#towers-of-hanoi) | the number of disks |
| [queens.mc](queens.mc) | [Eight queens](#eight-queens) | |
| [sudoku.mc](sudoku.mc) | [Sudoku](#sudoku) | nine rows with nine digits, with 0 for an empty cell |

## Number theory

### Greatest common divisor

Euclid's algorithm replaces the larger number by a remainder until nothing is left. The least common multiple follows from the result.

```math
\gcd(a, b) = \begin{cases} a & \text{if } b = 0 \\ \gcd(b,\; a \bmod b) & \text{otherwise} \end{cases}
\qquad\qquad
\mathrm{lcm}(a, b) = \frac{a \cdot b}{\gcd(a, b)}
```

The example at the top computes $\gcd(12, 18) = 6$ and $\mathrm{lcm}(12, 18) = 36$.

### Prime numbers

The sieve of Eratosthenes crosses out the multiples of every prime number $p$. What remains is prime. It can start at $p^2$, because smaller multiples have a smaller prime factor:

```math
p^2,\quad p^2 + p,\quad p^2 + 2p,\quad \dots
```

```console
$ ./minic samples/primes.mc | xargs
2 3 5 7 11 13 17 19 23 29 31 37 41 43 47 53 59 61 67 71 73 79 83 89 97
```

### Prime factors

Every number greater than 1 is a product of prime numbers, in only one way:

```math
n = p_1^{e_1} \cdot p_2^{e_2} \cdots p_k^{e_k}
\qquad\qquad
360 = 2^3 \cdot 3^2 \cdot 5
```

The program divides by 2, 3, 4 and so on, as often as possible. It can stop at $p^2 > n$, because what is left of $n$ then has to be prime.

```console
$ echo 360 | ./minic samples/factors.mc | xargs
2 2 2 3 3 5
```

### Totient function

Euler's function $\varphi(n)$ counts the numbers from 1 to $n$ that have no common factor with $n$. The product runs over the prime factors of $n$:

```math
\varphi(n) = n \prod_{p \,\mid\, n} \left(1 - \frac{1}{p}\right)
\qquad\qquad
\varphi(12) = 12 \cdot \frac{1}{2} \cdot \frac{2}{3} = 4
```

The four numbers for 12 are 1, 5, 7 and 11.

```console
$ echo 12 | ./minic samples/totient.mc
4
```

### Modular power

Repeated squaring computes $b^e \bmod m$ with about $2 \log_2 e$ multiplications instead of $e$:

```math
b^e = \begin{cases} 1 & \text{if } e = 0 \\ \left(b^2\right)^{e/2} & \text{if } e \text{ is even} \\ b \cdot \left(b^2\right)^{(e-1)/2} & \text{if } e \text{ is odd} \end{cases}
```

The example confirms Fermat's little theorem, $a^{p-1} \equiv 1 \pmod p$, for $a = 2$ and the prime number $p = 101$.

```console
$ echo 2 100 101 | ./minic samples/power.mc
1
```

### Chinese remainder theorem

If the moduli have no common factors, there is exactly one solution below their product:

```math
x \equiv r_1 \pmod{m_1}, \quad x \equiv r_2 \pmod{m_2}, \quad \dots, \quad x \equiv r_k \pmod{m_k}
```

The program adds one congruence after the other. If $x$ solves the first ones, and $M$ is the product of their moduli, then this number also solves the next one, $x' \equiv r \pmod m$:

```math
x' = x + M \cdot \left( (r - x) \cdot M^{-1} \bmod m \right)
```

The extended Euclidean algorithm finds the inverse $M^{-1}$ modulo $m$. The example is about 1,700 years old: which number has the remainder 2 when divided by 3, the remainder 3 when divided by 5, and the remainder 2 when divided by 7?

```console
$ echo "3  2 3  3 5  2 7" | ./minic samples/remainders.mc
23
```

### Pythagorean triples

Euclid's formula finds all right triangles whose sides are integers without a common factor. It needs all $m > n > 0$ that have no common factor and are not both odd:

```math
a = m^2 - n^2, \qquad b = 2mn, \qquad c = m^2 + n^2
\qquad\Longrightarrow\qquad
a^2 + b^2 = c^2
```

```console
$ ./minic samples/pythagoras.mc | xargs -n 3
3 4 5
5 12 13
15 8 17
7 24 25
21 20 29
9 40 41
35 12 37
```

### Collatz conjecture

Does this function lead to 1 from every positive number, if it is applied again and again? Nobody knows.

```math
f(n) = \begin{cases} n / 2 & \text{if } n \text{ is even} \\ 3n + 1 & \text{if } n \text{ is odd} \end{cases}
```

From 6, it takes eight steps:

```mermaid
flowchart LR
    6 --> 3 --> 10 --> 5 --> 16 --> 8 --> 4 --> 2 --> 1
```

The program finds the number below 10000 with the longest way, and the length of that way.

```console
$ ./minic samples/collatz.mc | xargs
6171 261
```

### Armstrong numbers

These numbers are the sum of the cubes of their digits $a$, $b$ and $c$:

```math
100a + 10b + c = a^3 + b^3 + c^3
\qquad\qquad
153 = 1^3 + 5^3 + 3^3
```

```console
$ ./minic samples/armstrong.mc | xargs
153 370 371 407
```

### Perfect numbers

A perfect number is the sum of its divisors, not counting itself:

```math
n = \sum_{d \,\mid\, n,\; d < n} d
\qquad\qquad
28 = 1 + 2 + 4 + 7 + 14
```

```console
$ ./minic samples/perfect.mc | xargs
6 28 496
```

All even perfect numbers have the form $2^{p-1} (2^p - 1)$, where $2^p - 1$ is prime. The three numbers belong to $p = 2$, $3$ and $5$.

### Kaprekar routine

Take a number with four digits. Sort the digits in descending order to get $D(n)$, and in ascending order to get $A(n)$. Then subtract:

```math
K(n) = D(n) - A(n)
\qquad\qquad
K(3524) = 5432 - 2345 = 3087
```

After at most seven steps, this leads to 6174, unless all four digits are the same.

```console
$ echo 3524 | ./minic samples/kaprekar.mc | xargs
3524 3087 8352 6174
```

## Sequences and counting

### Fibonacci numbers

Each number is the sum of the two before it: $F_0 = 0$, $F_1 = 1$ and $F_n = F_{n-1} + F_{n-2}$. They also appear in the powers of a matrix:

```math
\begin{pmatrix} 1 & 1 \\ 1 & 0 \end{pmatrix}^{n} = \begin{pmatrix} F_{n+1} & F_n \\ F_n & F_{n-1} \end{pmatrix}
```

Repeated squaring, as for the [modular power](#modular-power), needs only about $\log_2 n$ rounds. The example is the largest Fibonacci number that fits into an integer.

```console
$ echo 46 | ./minic samples/fibonacci.mc
1836311903
```

### Binomial coefficients

There are $\binom{n}{k}$ ways to choose $k$ of $n$ things. In Pascal's triangle, each number is the sum of the two above it:

```math
\binom{n}{k} = \binom{n-1}{k-1} + \binom{n-1}{k}
\qquad\qquad
(a + b)^n = \sum_{k=0}^{n} \binom{n}{k} a^{n-k} b^k
```

```console
$ echo 6 | ./minic samples/pascal.mc | xargs
1 6 15 20 15 6 1
```

### Catalan numbers

$C_n$ is the number of binary trees with $n$ nodes, and also the number of ways to nest $n$ pairs of parentheses. A tree has a root, a left tree with $i$ nodes, and a right tree with the remaining ones:

```math
C_0 = 1, \qquad
C_n = \sum_{i=0}^{n-1} C_i \, C_{n-1-i} = \frac{1}{n+1} \binom{2n}{n}
```

For $n = 3$, these are the five trees. L and R stand for a left and a right child:

```mermaid
flowchart TD
    a1(( )) -- L --> a2(( )) -- L --> a3(( ))
    b1(( )) -- L --> b2(( )) -- R --> b3(( ))
    c1(( )) -- L --> c2(( ))
    c1 -- R --> c3(( ))
    d1(( )) -- R --> d2(( )) -- L --> d3(( ))
    e1(( )) -- R --> e2(( )) -- R --> e3(( ))
```

```console
$ ./minic samples/catalan.mc | head -10 | xargs
1 1 2 5 14 42 132 429 1430 4862
```

### Partitions

$p(n)$ is the number of ways to write $n$ as a sum, regardless of the order. For example, $p(5) = 7$:

```math
5 = 4+1 = 3+2 = 3+1+1 = 2+2+1 = 2+1+1+1 = 1+1+1+1+1
```

Euler found a recurrence that needs only a few earlier values, at distances that are called pentagonal numbers. It starts with $p(0) = 1$, and $p(n) = 0$ for negative $n$:

```math
p(n) = \sum_{k \ge 1} (-1)^{k+1} \left[ p\!\left(n - \frac{k(3k-1)}{2}\right) + p\!\left(n - \frac{k(3k+1)}{2}\right) \right]
```

```console
$ echo 100 | ./minic samples/partitions.mc
190569292
```

### Josephus problem

$n$ people stand in a circle, and every $k$-th is removed until one is left. After the first removal, the same problem remains with $n - 1$ people, only that the counting starts $k$ places further on. With positions counted from 0:

```math
J(1) = 0, \qquad J(n) = \left( J(n-1) + k \right) \bmod n
```

The program counts positions from 1, so it writes $J(n) + 1$. In the story of Josephus there are 41 people, and every third is removed:

```console
$ echo 41 3 | ./minic samples/josephus.mc
31
```

## Roots, geometry and matrices

### Square root

Newton's method also works with integers. It starts above the root, and stops when the next value is not smaller:

```math
x_{i+1} = \left\lfloor \frac{1}{2} \left( x_i + \left\lfloor \frac{n}{x_i} \right\rfloor \right) \right\rfloor
\qquad\longrightarrow\qquad
\left\lfloor \sqrt{n} \right\rfloor
```

Because $\sqrt{2 \cdot 10^8} = 10^4 \sqrt{2}$, the example computes the first digits of $\sqrt{2} = 1.4142\dots$

```console
$ echo 200000000 | ./minic samples/sqrt.mc
14142
```

### Digits of pi

A spigot algorithm produces digits one after the other, using only small integers. This one goes back to Rabinowitz and Wagon, and to this series:

```math
\pi = \sum_{k=0}^{\infty} \frac{2^{k+1} \, (k!)^2}{(2k+1)!}
= 2 + \frac{1}{3} \left( 2 + \frac{2}{5} \left( 2 + \frac{3}{7} \left( 2 + \cdots \right) \right) \right)
```

The right side can be read as the number $2.222\dots$ in a number system whose places are worth $\frac{1}{3}$, $\frac{2}{5}$, $\frac{3}{7}$ and so on of the place before. Converting it to the decimal system gives the digits. Every number in the output stands for four digits, so 288 means 0288.

```console
$ ./minic samples/pi.mc | xargs
3141 5926 5358 9793 2384 6264 3383 2795 288 4197 1693 9937 5105
```

### Points in a circle

How many points with integer coordinates lie in a circle with the radius $r$? Gauss asked this question. Each point stands for a square with the area 1, so the number is close to the area of the circle:

```math
N(r) = \sum_{x=-r}^{r} \left( 2 \left\lfloor \sqrt{r^2 - x^2} \right\rfloor + 1 \right) \approx \pi r^2
```

The program needs no roots. It follows the edge of the circle from the top to the right. The result for $r = 1000$ shows the first digits of $\pi$:

```console
$ echo 1000 | ./minic samples/circle.mc
3141549
```

### Determinant

Gaussian elimination needs fractions. The algorithm of Bareiss avoids them, because the division by the previous pivot element is always exact:

```math
a_{ij}^{(k+1)} = \frac{a_{ij}^{(k)} \, a_{kk}^{(k)} - a_{ik}^{(k)} \, a_{kj}^{(k)}}{a_{k-1,k-1}^{(k-1)}}
\qquad\qquad
\det \begin{pmatrix} 2 & 0 & 1 \\ 1 & 3 & 2 \\ 1 & 1 & 4 \end{pmatrix} = 18
```

The last element that remains is the determinant. Every exchange of two rows changes its sign.

```console
$ echo "3  2 0 1  1 3 2  1 1 4" | ./minic samples/determinant.mc
18
```

### Magic squares

All rows, columns and diagonals of a magic square have the same sum $S$. For an odd number of rows $n$, there is a formula for the number in row $i$ and column $j$, counted from 1:

```math
a_{ij} = n \left( \left( i + j - 1 + \left\lfloor \frac{n}{2} \right\rfloor \right) \bmod n \right) + \left( (i + 2j - 2) \bmod n \right) + 1
\qquad\qquad
S = \frac{n (n^2 + 1)}{2}
```

```console
$ echo 3 | ./minic samples/magic.mc | xargs -n 3
8 1 6
3 5 7
4 9 2
```

## Algorithms

### Insertion sort

The part on the left is always sorted. The next number moves to the left until it is in its place. This takes up to $\frac{n(n-1)}{2}$ moves.

```mermaid
flowchart LR
    next["take the next number"] --> larger{"is the number to<br>its left larger?"}
    larger -- yes --> move["move that number<br>to the right"] --> larger
    larger -- no --> put["put the number here"]
    put -- "numbers left" --> next
    put -- "none left" --> done([sorted])
```

```console
$ echo "7  3 9 2 7 5 8 1" | ./minic samples/sort.mc | xargs
1 2 3 5 7 8 9
```

### Heapsort

A heap is a binary tree in which no child is larger than its parent, so the largest number is at the top. The program turns the numbers 3 9 2 7 5 8 1 into this heap:

```mermaid
flowchart TD
    a((9)) --> b((7)) & c((8))
    b --> d((3)) & e((5))
    c --> f((2)) & g((1))
```

An array can hold the tree without any links: the children of element $i$ are the elements $2i + 1$ and $2i + 2$. To sort, the program exchanges the top with the last number of the heap, shortens the heap by one, and lets the new top sink to its place. Each of the $n$ rounds takes at most $\log_2 n$ exchanges.

```console
$ echo "7  3 9 2 7 5 8 1" | ./minic samples/heapsort.mc | xargs
1 2 3 5 7 8 9
```

### Binary search

In a sorted list, one comparison rules out half of the numbers. A list of $n$ numbers needs at most $\lfloor \log_2 n \rfloor + 1$ rounds.

```mermaid
flowchart TD
    start(["look at the whole list"]) --> empty{"is anything left?"}
    empty -- no --> missing(["not found: -1"])
    empty -- yes --> compare{"compare the number<br>in the middle"}
    compare -- "it is the wanted number" --> found(["its position"])
    compare -- "it is too small" --> right["keep the right half"] --> empty
    compare -- "it is too large" --> left["keep the left half"] --> empty
```

The example looks for 11 among seven numbers. Its position is 4, counted from 0.

```console
$ echo "7  2 3 5 7 11 13 17  11" | ./minic samples/search.mc
4
```

### Shortest paths

Dijkstra's algorithm finds the shortest way from place 0 to every other place. It always continues from the nearest place that is not done yet, because no detour can make the way to that place shorter.

```mermaid
flowchart LR
    0((0)) ---|4| 1((1))
    0 ===|1| 2((2))
    2 ===|2| 1
    1 ===|5| 3((3))
    2 ---|8| 3
    2 ---|10| 4((4))
    3 ===|2| 4
    1 ---|9| 4
    5((5))
```

The thick lines are the roads that shortest ways use. The way to place 1, for example, leads through place 2 and has the length 3 instead of 4. No road leads to place 5, so its result is -1.

```console
$ echo "6 8  0 1 4  0 2 1  2 1 2  1 3 5  2 3 8  2 4 10  3 4 2  1 4 9" | ./minic samples/dijkstra.mc | xargs
0 3 1 8 10 -1
```

### Knapsack problem

Which items have the largest total value, if their total weight is limited? With $n$ items there are $2^n$ choices. Dynamic programming avoids trying them all. $B_i(c)$ is the largest value with the first $i$ items and the capacity $c$. Item $i$, with the weight $w_i$ and the value $v_i$, either stays out or goes in:

```math
B_i(c) = \begin{cases} B_{i-1}(c) & \text{if } w_i > c \\ \max \left( B_{i-1}(c),\; B_{i-1}(c - w_i) + v_i \right) & \text{otherwise} \end{cases}
```

```mermaid
flowchart LR
    without["B(i-1, c)"] -- "leave item i out" --> best["B(i, c)"]
    with["B(i-1, c - w)"] -- "put item i in: + v" --> best
```

The example has the capacity 10 and four items. The best choice is the second and the fourth, with the weight 4 + 3 and the value 40 + 50.

```console
$ echo "10 4  5 10  4 40  6 30  3 50" | ./minic samples/knapsack.mc
90
```

### Towers of Hanoi

A tower of disks has to move from peg 1 to peg 3. Only one disk moves at a time, and never onto a smaller one. To move a tower, move everything above its largest disk out of the way, move that disk, and put the rest on top of it. This is the tree of the calls for three disks:

```mermaid
flowchart TD
    a["disk 3: 1 to 3"] --> b["disk 2: 1 to 2"] & c["disk 2: 2 to 3"]
    b --> d["disk 1: 1 to 3"] & e["disk 1: 3 to 2"]
    c --> f["disk 1: 2 to 1"] & g["disk 1: 1 to 3"]
```

Read from left to right, the tree gives the moves. The number 13 means from peg 1 to peg 3. The number of moves is

```math
T(n) = 2\,T(n-1) + 1 = 2^n - 1
```

```console
$ echo 3 | ./minic samples/hanoi.mc | xargs
13 12 32 13 21 23 13
```

### Eight queens

Eight queens have to stand on a chessboard so that none attacks another. Each row gets one queen. The queens in the rows $i$ and $j$, in the columns $c_i$ and $c_j$, do not attack each other if

```math
c_i \ne c_j \qquad \text{and} \qquad |c_i - c_j| \ne |i - j|
```

The program places one queen after the other. When no column is left for a queen, it goes back and moves the previous one. This is the search on a board with four rows and columns, for the first two columns of the first queen. The other two are a mirror image.

```mermaid
flowchart TD
    start([empty board]) --> a["row 0: column 0"] & b["row 0: column 1"]
    a --> a2["row 1: column 2"] & a3["row 1: column 3"]
    a2 --> x1(["no place in row 2"])
    a3 --> a31["row 2: column 1"] --> x2(["no place in row 3"])
    b --> b3["row 1: column 3"] --> b30["row 2: column 0"] --> b302["row 3: column 2"] --> found([solution])
```

The program counts the solutions for eight queens.

```console
$ ./minic samples/queens.mc
92
```

### Sudoku

The search works as for the [eight queens](#eight-queens): try a digit, continue, and go back if it leads nowhere.

```mermaid
flowchart TD
    cell["go to the next empty cell"] --> any{"is there one?"}
    any -- no --> solved([solved])
    any -- yes --> digit{"is there another digit that is not<br>in its row, column or box?"}
    digit -- yes --> write["write the digit"] --> cell
    digit -- no --> back["clear the cell and<br>go back to the one before"] --> digit
```

```console
$ echo 530070000 600195000 098000060 800060003 400803001 700020006 060000280 000419005 000080079 | ./minic samples/sudoku.mc
534678912
672195348
198342567
859761423
426853791
713924856
961537284
287419635
345286179
```
