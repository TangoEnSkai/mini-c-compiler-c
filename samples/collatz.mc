/* Finds the number below 10000 that takes the most steps to reach 1 when even
 * numbers are halved, and odd numbers are tripled and increased by one. Writes the
 * number and its steps. */
const int limit = 10000;

int steps(int n)
{
    int count;
    while (n != 1) {
        if (n % 2 == 0) n /= 2;
        else n = 3 * n + 1;
        ++count;
    }
    return count;
}

void main()
{
    int n = 1, best = 1, most = 0;
    while (n < limit) {
        int count;
        count = steps(n);
        if (count > most) {
            most = count;
            best = n;
        }
        ++n;
    }
    write(best);
    write(most);
}
