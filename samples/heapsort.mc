/* Reads how many numbers follow, and up to 100 numbers. Writes them in ascending
 * order. Uses a heap: a binary tree in an array, in which the children of element i
 * are the elements 2i + 1 and 2i + 2, and no child is larger than its parent. */
int numbers[100];

/* Moves an element down until none of its children is larger. */
void sift_down(int a[], int length, int i)
{
    int child;
    child = 2 * i + 1;
    while (child < length) {
        int element;
        if (child + 1 < length && a[child + 1] > a[child]) ++child;
        if (a[i] >= a[child]) return;
        element = a[i];
        a[i] = a[child];
        a[child] = element;
        i = child;
        child = 2 * i + 1;
    }
}

void sort(int a[], int length)
{
    int i;
    i = length / 2;
    while (i-- > 0) sift_down(a, length, i);
    while (length-- > 1) { // moves the largest element behind the heap
        int largest;
        largest = a[0];
        a[0] = a[length];
        a[length] = largest;
        sift_down(a, length, 0);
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
