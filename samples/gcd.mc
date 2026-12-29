/* Reads two positive numbers. Writes their greatest common divisor, which it finds
 * with Euclid's algorithm, and their least common multiple. */
int gcd(int a, int b)
{
    if (b == 0) return a;
    return gcd(b, a % b);
}

void main()
{
    int a, b;
    a = read();
    b = read();
    write(gcd(a, b));
    write(a / gcd(a, b) * b);
}
