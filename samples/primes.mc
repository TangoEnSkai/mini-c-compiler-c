/* Writes the prime numbers up to 100, using the sieve of Eratosthenes. */
const int limit = 100;
int is_composite[101];

void main()
{
    int n = 2;
    while (n <= limit) {
        if (!is_composite[n]) {
            int multiple;
            write(n);
            multiple = n * n; // smaller multiples have a smaller factor
            while (multiple <= limit) {
                is_composite[multiple] = 1;
                multiple += n;
            }
        }
        ++n;
    }
}
