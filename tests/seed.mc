/* A starting point for the fuzzer, full of code that the optimizer changes. */
const int zero = 0, two = 2;
int g = 7, a[3];

int f(int x, int p[])
{
    if (!(x < 3)) write(x);
    if (!(x >= g) || x == 0) p[1] += 2;
    while (1) { if (x-- <= 0) return p[1]; else p[two] = x + 1; }
    return 5;
}

int unused(int x) { return x / 0; }

void main()
{
    int i = 3;
    a[0] = 2 * 3 + 4; a[2] = -1;
    write(a[0] + a[two - 1] * 1 - 0);
    while (i > 0 && 1) {
        write(!(i > 1)); write(!(i <= 1)); write(!(i == 1)); write(!(i != 1));
        write(!(i < 2)); write(!(i >= 2));
        write((i > 1 && g) + 1); write((i == 2 || !g) * 1 - 1); write(!(i > 2 && g) == 0);
        if (i != 0) { if (i == 2) write(f(i, a)); else ; } else write(9);
        i = i - 1;
    }
    g + 1; g / two; a[i]; -g; f(1, a) * 5; (a[1] = 5) + 1;
    if (-1) write(8);
    if (0) write(1); else if (two) write(2147483647 + 1);
    write(-7 / two + -7 % two);
    write(a[i + 1] = i++ + 1);
    i / 1;
    if (g) i / zero;
    a[3] = 1;
}
