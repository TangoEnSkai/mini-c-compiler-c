/* Reads a number with four digits. Sorts its digits in descending and in ascending
 * order, subtracts the smaller number from the larger one, and repeats this until
 * the number no longer changes. Writes every number on the way. */
int next(int n)
{
    int digits[4], i, large, small;
    while (i < 4) { // inserts each digit into the sorted ones
        int j;
        j = i++;
        while (j > 0 && digits[j - 1] < n % 10) {
            digits[j] = digits[j - 1];
            --j;
        }
        digits[j] = n % 10;
        n /= 10;
    }
    i = 0;
    while (i < 4) {
        large = large * 10 + digits[i];
        small = small * 10 + digits[3 - i];
        ++i;
    }
    return large - small;
}

void main()
{
    int n;
    n = read();
    write(n);
    while (next(n) != n) {
        n = next(n);
        write(n);
    }
}
