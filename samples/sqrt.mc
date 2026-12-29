/* Reads a number that is not negative and writes its square root, rounded down.
 * Uses Newton's method with integers. */
int square_root(int n)
{
    int x, next;
    if (n == 0) return 0;
    next = n / 2 + 1; // not less than the root
    x = next + 1;
    while (next < x) {
        x = next;
        next = (x + n / x) / 2;
    }
    return x;
}

void main() { write(square_root(read())); }
