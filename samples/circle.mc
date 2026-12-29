/* Reads a radius, which can be up to 26000. Writes how many points with integer
 * coordinates lie inside or on the circle around the origin. */
void main()
{
    int r, x, y, count;
    r = read();
    y = r;
    while (x <= r) {
        while (x * x + y * y > r * r) --y;
        // The column has the points from -y to y. Column -x has the same number.
        if (x == 0) count += 2 * y + 1;
        else count += 2 * (2 * y + 1);
        ++x;
    }
    write(count);
}
