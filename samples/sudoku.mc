/* Solves a Sudoku by trying. Reads its nine rows as numbers with nine digits, in
 * which 0 stands for an empty cell. Writes the rows of the solution, or 0 if there is
 * none. */
int cells[81];

/* Tells whether a digit is not yet in the row, the column and the box of a cell. */
int is_free(int cell, int digit)
{
    int row, column, i;
    row = cell / 9;
    column = cell % 9;
    while (i < 9) {
        if (cells[row * 9 + i] == digit || cells[i * 9 + column] == digit) return 0;
        if (cells[(row / 3 * 3 + i / 3) * 9 + column / 3 * 3 + i % 3] == digit) return 0;
        ++i;
    }
    return 1;
}

/* Fills the empty cells from a cell on. Returns whether that is possible. */
int solve(int cell)
{
    int digit;
    if (cell == 81) return 1;
    if (cells[cell] != 0) return solve(cell + 1);
    while (++digit <= 9) {
        if (is_free(cell, digit)) {
            cells[cell] = digit;
            if (solve(cell + 1)) return 1;
            cells[cell] = 0;
        }
    }
    return 0;
}

void main()
{
    int cell = 0, number;
    while (cell < 81) {
        int column = 9;
        number = read();
        while (column-- > 0) {
            cells[cell + column] = number % 10;
            number /= 10;
        }
        cell += 9;
    }
    if (!solve(0)) {
        write(0);
        return;
    }
    cell = number = 0;
    while (cell < 81) {
        number = number * 10 + cells[cell++];
        if (cell % 9 == 0) {
            write(number);
            number = 0;
        }
    }
}
