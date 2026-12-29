/* Reads a positive number n and writes how many of the numbers from 1 to n have
 * no common factor with it: Euler's totient function. */
int totient(int n)
{
    int result, p = 2;
    result = n;
    while (p <= n / p) {
        if (n % p == 0) {
            result -= result / p; // result * (1 - 1/p)
            while (n % p == 0) n /= p;
        }
        ++p;
    }
    if (n > 1) result -= result / n;
    return result;
}

void main() { write(totient(read())); }
