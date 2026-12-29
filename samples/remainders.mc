/* Solves a system of congruences with the Chinese remainder theorem. Reads their
 * number, and then the remainder and the modulus of each. The moduli must not have
 * common factors. Writes the smallest solution. */

/* Returns the number x with a * x = 1 modulo m, using the extended Euclidean
 * algorithm. In every step, r = a * s modulo m holds for both pairs. */
int inverse(int a, int m)
{
    int r, s = 1, next_r, next_s = 0;
    r = a;
    next_r = m;
    while (next_r != 0) {
        int quotient, old;
        quotient = r / next_r;
        old = r;
        r = next_r;
        next_r = old - quotient * next_r;
        old = s;
        s = next_s;
        next_s = old - quotient * next_s;
    }
    return (s % m + m) % m;
}

void main()
{
    int count, x = 0, product = 1;
    count = read();
    while (count-- > 0) {
        int remainder, modulus, steps;
        remainder = read();
        modulus = read();
        // Adding the product keeps all earlier remainders. How often is it needed?
        steps = (remainder - x) % modulus * inverse(product % modulus, modulus) % modulus;
        x += (steps + modulus) % modulus * product;
        product *= modulus;
    }
    write(x);
}
