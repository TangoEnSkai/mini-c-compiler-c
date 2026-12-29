/* Reads n, which can be up to 121, and writes in how many ways it can be written as
 * a sum of positive numbers, regardless of their order. Uses Euler's recurrence
 * with pentagonal numbers. */
int partitions[122];

/* Returns the number of partitions of n, which is 0 for negative numbers. */
int get(int n)
{
    if (n < 0) return 0;
    return partitions[n];
}

void main()
{
    int n, i = 1;
    n = read();
    partitions[0] = 1;
    while (i <= n) {
        int k, sign;
        k = sign = 1;
        while (k * (3 * k - 1) / 2 <= i) {
            partitions[i] += sign * (get(i - k * (3 * k - 1) / 2) + get(i - k * (3 * k + 1) / 2));
            sign = -sign;
            ++k;
        }
        ++i;
    }
    write(partitions[n]);
}
