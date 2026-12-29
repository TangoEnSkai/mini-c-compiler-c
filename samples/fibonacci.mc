/* Reads n and writes the Fibonacci number F(n), as an element of the n-th power of
 * a matrix. The largest one that fits into an integer is F(46). */

/* Stores the product of two matrices in the first one. A matrix with the rows
 * (a b) and (c d) is an array with the elements a, b, c, d. */
void multiply(int x[], int y[])
{
    int a, b, c;
    a = x[0] * y[0] + x[1] * y[2];
    b = x[0] * y[1] + x[1] * y[3];
    c = x[2] * y[0] + x[3] * y[2];
    x[3] = x[2] * y[1] + x[3] * y[3];
    x[0] = a;
    x[1] = b;
    x[2] = c;
}

void main()
{
    int n, result[4], square[4];
    n = read();
    result[0] = result[3] = 1; // the identity matrix
    square[0] = square[1] = square[2] = 1;
    while (n > 0) {
        if (n % 2 == 1) multiply(result, square);
        multiply(square, square);
        n /= 2;
    }
    write(result[1]);
}
