/* Reads an odd number n and writes a magic square with n rows, row by row. All its
 * rows, columns and diagonals have the same sum. */
void main()
{
    int n, row = 1;
    n = read();
    while (row <= n) {
        int column;
        column = 1;
        while (column <= n) {
            write(n * ((row + column - 1 + n / 2) % n) + (row + 2 * column - 2) % n + 1);
            ++column;
        }
        ++row;
    }
}
