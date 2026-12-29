/* Reads a positive number and writes its prime factors in ascending order. */
void main()
{
    int n, p = 2;
    n = read();
    while (p <= n / p) { // the same as p * p <= n, but cannot overflow
        while (n % p == 0) {
            write(p);
            n /= p;
        }
        ++p;
    }
    if (n > 1) write(n); // what is left has no factor up to its square root
}
