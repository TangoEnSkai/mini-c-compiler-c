/* Sorts numbers from the input: first how many, then the numbers. */
int numbers[100];

void sort(int a[], int n)
{
    int i;
    i = 1;
    while (i < n) {
        int j, moving;
        j = i;
        moving = a[i];
        while (j > 0 && a[j - 1] > moving) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = moving;
        ++i;
    }
}

void main()
{
    int n, i;
    n = read();
    while (i < n) numbers[i++] = read();
    sort(numbers, n);
    i = 0;
    while (i < n) write(numbers[i++]);
}
