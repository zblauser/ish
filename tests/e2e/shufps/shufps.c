#include <stdio.h>
static int fails;
#define EQ(a, b) do { if ((a) != (b)) { printf("FAIL line %d: %s\n", __LINE__, #a " == " #b); fails++; } } while (0)
typedef float v4f __attribute__((vector_size(16)));
typedef double v2d __attribute__((vector_size(16)));
int main(void) {
    v4f a = {1, 2, 3, 4}, b = {5, 6, 7, 8}, r;
    r = a; __asm__("shufps $0xe4, %1, %0" : "+x"(r) : "x"(b)); EQ(r[0], 1); EQ(r[1], 2); EQ(r[2], 7); EQ(r[3], 8);
    // lane 1 takes lane 0, after lane 0 is overwritten
    r = a; __asm__("shufps $0x01, %1, %0" : "+x"(r) : "x"(b)); EQ(r[0], 2); EQ(r[1], 1); EQ(r[2], 5); EQ(r[3], 5);
    r = a; __asm__("shufps $0xe2, %0, %0" : "+x"(r)); EQ(r[0], 3); EQ(r[1], 1); EQ(r[2], 3); EQ(r[3], 4);
    r = a; __asm__("shufps $0x1b, %1, %0" : "+x"(r) : "m"(b)); EQ(r[0], 4); EQ(r[1], 3); EQ(r[2], 6); EQ(r[3], 5);
    v2d c = {1.5, 2.5}, d = {3.5, 4.5}, e;
    e = c; __asm__("shufpd $1, %0, %0" : "+x"(e)); EQ(e[0], 2.5); EQ(e[1], 1.5);
    e = c; __asm__("shufpd $2, %1, %0" : "+x"(e) : "x"(d)); EQ(e[0], 1.5); EQ(e[1], 4.5);
    e = c; __asm__("shufpd $3, %1, %0" : "+x"(e) : "m"(d)); EQ(e[0], 2.5); EQ(e[1], 4.5);
    printf(fails ? "shufps: %d failed\n" : "shufps: ok\n", fails);
    return fails != 0;
}
