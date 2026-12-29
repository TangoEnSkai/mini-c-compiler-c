/* Writes the first 20 Catalan numbers. Number n says, for example, how many binary
 * trees with n nodes there are. */
const int count = 20;
int catalan[20];

void main()
{
    int n = 1;
    catalan[0] = 1;
    write(1);
    while (n < count) {
        int left;
        // The root has a left tree of any size, and the rest on the right.
        while (left < n) {
            catalan[n] += catalan[left] * catalan[n - 1 - left];
            ++left;
        }
        left = 0;
        write(catalan[n++]);
    }
}
