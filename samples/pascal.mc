/* Reads n, which can be up to 33, and writes row n of Pascal's triangle: the
 * binomial coefficients. */
int row[34];

void main()
{
    int n, i;
    n = read();
    row[0] = 1;
    while (i++ < n) {
        int k;
        k = i;
        // From right to left, so that row[k - 1] still belongs to the previous row.
        while (k > 0) {
            row[k] += row[k - 1];
            --k;
        }
    }
    i = 0;
    while (i <= n) write(row[i++]);
}
