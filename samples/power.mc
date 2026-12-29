/* Reads a base, an exponent and a modulus. Writes the remainder of the power,
 * which it computes by repeated squaring. The modulus can be up to 46341, so that
 * the product of two remainders fits into an integer. */
int power(int base, int exponent, int modulus)
{
    int result;
    result = 1 % modulus;
    base %= modulus;
    while (exponent > 0) {
        if (exponent % 2 == 1) result = result * base % modulus;
        base = base * base % modulus;
        exponent /= 2;
    }
    return result;
}

void main() { write(power(read(), read(), read())); }
