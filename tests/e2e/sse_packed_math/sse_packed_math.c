#include <math.h>
#include <stdint.h>
#include <stdio.h>
static int fails;
#define EQ(a, b) do { if ((a) != (b)) { printf("FAIL line %d: %s\n", __LINE__, #a " == " #b); fails++; } } while (0)
typedef float v4f __attribute__((vector_size(16)));
typedef double v2d __attribute__((vector_size(16)));
int main(void) {
    v2d a = {1.0, -9.0}, b = {4.0, 3.0}, c;
    c = a; __asm__("divpd %1, %0" : "+x"(c) : "x"(b)); EQ(c[0], 0.25); EQ(c[1], -3.0);
    c = a; __asm__("minpd %1, %0" : "+x"(c) : "x"(b)); EQ(c[0], 1.0); EQ(c[1], -9.0);
    c = a; __asm__("maxpd %1, %0" : "+x"(c) : "m"(b)); EQ(c[0], 4.0); EQ(c[1], 3.0);
    __asm__("sqrtpd %1, %0" : "=x"(c) : "x"(b)); EQ(c[0], 2.0); EQ(c[1], sqrt(3.0));
    v4f p = {1, 2, -8, 9}, q = {2, 4, 2, 3}, s;
    s = p; __asm__("divps %1, %0" : "+x"(s) : "x"(q)); EQ(s[0], 0.5f); EQ(s[2], -4.0f); EQ(s[3], 3.0f);
    s = p; __asm__("minps %1, %0" : "+x"(s) : "x"(q)); EQ(s[0], 1.0f); EQ(s[2], -8.0f); EQ(s[3], 3.0f);
    s = p; __asm__("maxps %1, %0" : "+x"(s) : "x"(q)); EQ(s[1], 4.0f); EQ(s[3], 9.0f);
    __asm__("sqrtps %1, %0" : "=x"(s) : "x"(q)); EQ(s[1], 2.0f);
    printf(fails ? "sse-packed-math: %d failed\n" : "sse-packed-math: ok\n", fails);
    return fails != 0;
}
