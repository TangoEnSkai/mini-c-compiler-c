/* Reads the size of a square matrix, which can be up to 10, and its elements row by
 * row. Writes its determinant. The algorithm of Bareiss needs no fractions: all its
 * divisions are exact. */
int matrix[100];

void swap_rows(int a[], int n, int row, int other)
{
    int i;
    while (i < n) {
        int element;
        element = a[row * n + i];
        a[row * n + i] = a[other * n + i];
        a[other * n + i] = element;
        ++i;
    }
}

int determinant(int a[], int n)
{
    int sign = 1, previous = 1, k = 0;
    while (k < n - 1) {
        int row, i;
        row = k;
        while (row < n && a[row * n + k] == 0) ++row;
        if (row == n) return 0;
        if (row != k) {
            swap_rows(a, n, row, k);
            sign = -sign;
        }
        i = k + 1;
        while (i < n) {
            int j;
            j = k + 1;
            while (j < n) {
                a[i * n + j] = (a[i * n + j] * a[k * n + k] - a[i * n + k] * a[k * n + j]) / previous;
                ++j;
            }
            ++i;
        }
        previous = a[k * n + k];
        ++k;
    }
    return sign * a[n * n - 1];
}

void main()
{
    int n, i;
    n = read();
    while (i < n * n) matrix[i++] = read();
    write(determinant(matrix, n));
}
