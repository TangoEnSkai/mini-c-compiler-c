/* Reads n and k. n people stand in a circle, and every k-th is removed until one is
 * left. Writes the position of that person, counted from 1. */
void main()
{
    int n, k, people = 1, position = 0; // counted from 0
    n = read();
    k = read();
    while (people < n) {
        ++people;
        position = (position + k) % people;
    }
    write(position + 1);
}
