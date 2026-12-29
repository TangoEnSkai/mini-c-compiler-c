/* Reads the number of disks of the Towers of Hanoi and writes the moves that bring
 * them from peg 1 to peg 3. The move 12 takes a disk from peg 1 to peg 2. */
void move(int disks, int from, int to)
{
    int other;
    if (disks == 0) return;
    other = 6 - from - to; // the numbers of the pegs add up to 6
    move(disks - 1, from, other);
    write(10 * from + to);
    move(disks - 1, other, to);
}

void main() { move(read(), 1, 3); }
