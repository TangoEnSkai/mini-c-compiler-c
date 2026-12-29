/* Reads the capacity of a knapsack, which can be up to 1000, and the number of
 * items. Then reads the weight and the value of each item. Writes the largest value
 * that fits into the knapsack. */
int best[1001]; // the largest value for each capacity, with the items so far

void main()
{
    int capacity, items;
    capacity = read();
    items = read();
    while (items-- > 0) {
        int weight, value, c;
        weight = read();
        value = read();
        c = capacity;
        // From large to small, so that no item is taken twice.
        while (c >= weight) {
            if (best[c - weight] + value > best[c]) best[c] = best[c - weight] + value;
            --c;
        }
    }
    write(best[capacity]);
}
