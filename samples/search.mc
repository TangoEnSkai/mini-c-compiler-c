/* Reads how many numbers follow, up to 100 numbers in ascending order, and a number
 * to look for. Writes its position, counted from 0, or -1 if it is not there. Uses
 * binary search. */
int numbers[100];

int find(int a[], int length, int wanted)
{
    int low = 0, high;
    high = length - 1;
    while (low <= high) {
        int middle;
        middle = (low + high) / 2;
        if (a[middle] == wanted) return middle;
        if (a[middle] < wanted) low = middle + 1;
        else high = middle - 1;
    }
    return -1;
}

void main()
{
    int n, i;
    n = read();
    while (i < n) numbers[i++] = read();
    write(find(numbers, n, read()));
}
