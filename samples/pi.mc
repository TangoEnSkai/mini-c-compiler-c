/* Writes the first 52 digits of pi, four digits in each number, with the spigot
 * algorithm of Rabinowitz and Wagon. It only needs small integers. */
const int base = 10000;
// The digits of 1000 * pi in a number system in which position i counts (i - 1) / (2i - 1)
// times as much as the position before it. In that system, all digits of pi are 2.
int digits[183];

void main()
{
    int length = 182, i, carry;
    while (i <= length) digits[i++] = 2 * 1000;
    while (length > 0) {
        int sum;
        sum = 0;
        i = length;
        // Multiplies the number by the base. What leaves it on the left are new digits.
        while (i > 0) {
            sum = sum * i + digits[i] * base;
            digits[i] = sum % (2 * i - 1);
            sum /= 2 * i - 1;
            --i;
        }
        write(carry + sum / base);
        carry = sum % base;
        length -= 14; // enough positions for four digits
    }
}
