/* Writes all right triangles whose sides are integers without a common factor and
 * at most 50, using Euclid's formula. Each triangle is written as three sides. */
const int limit = 50;

int gcd(int a, int b)
{
    if (b == 0) return a;
    return gcd(b, a % b);
}

void main()
{
    int m = 2;
    while (m * m < limit) {
        int n = 1;
        while (n < m && m * m + n * n <= limit) {
            if ((m - n) % 2 == 1 && gcd(m, n) == 1) {
                write(m * m - n * n);
                write(2 * m * n);
                write(m * m + n * n);
            }
            ++n;
        }
        ++m;
    }
}
