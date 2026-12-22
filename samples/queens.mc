// Counts the ways to place eight queens on a chessboard so that none attacks another.
const int size = 8;
int column[8]; // the column of the queen in each row

int is_safe(int row, int c)
{
    int r;
    while (r < row) {
        int distance;
        distance = column[r] - c;
        if (distance == 0 || distance == row - r || distance == r - row) return 0;
        ++r;
    }
    return 1;
}

int solutions(int row)
{
    int c, count;
    if (row == size) return 1;
    while (c < size) {
        if (is_safe(row, c)) {
            column[row] = c;
            count += solutions(row + 1);
        }
        ++c;
    }
    return count;
}

void main() { write(solutions(0)); }
