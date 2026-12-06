#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int fails;
#define EQ(a, b) do { if ((a) != (b)) { printf("FAIL line %d: %s\n", __LINE__, #a " == " #b); fails++; } } while (0)
typedef float v4f __attribute__((vector_size(16)));
typedef double v2d __attribute__((vector_size(16)));
typedef int32_t v4i __attribute__((vector_size(16)));
int main(void) {
    int32_t r;
    double d; float f;
    v2d c; v4f s;
    // cvtsd2si / cvtss2si round to nearest even; out of range and NaN give INT32_MIN
    d = 2.5;  __asm__("cvtsd2si %1, %0" : "=r"(r) : "x"(d)); EQ(r, 2);
    d = 3.5;  __asm__("cvtsd2si %1, %0" : "=r"(r) : "x"(d)); EQ(r, 4);
    d = -1.5; __asm__("cvtsd2si %1, %0" : "=r"(r) : "x"(d)); EQ(r, -2);
    d = 1e10; __asm__("cvtsd2si %1, %0" : "=r"(r) : "x"(d)); EQ(r, INT32_MIN);
    d = NAN;  __asm__("cvtsd2si %1, %0" : "=r"(r) : "x"(d)); EQ(r, INT32_MIN);
    d = 7.25; __asm__("cvtsd2si %1, %0" : "=r"(r) : "m"(d)); EQ(r, 7);
    f = 0.5f; __asm__("cvtss2si %1, %0" : "=r"(r) : "x"(f)); EQ(r, 0);
    f = -2.6f; __asm__("cvtss2si %1, %0" : "=r"(r) : "m"(f)); EQ(r, -3);

    v4i i4 = {-3, 7, 100000, -1};
    __asm__("cvtdq2ps %1, %0" : "=x"(s) : "x"(i4)); EQ(s[0], -3.0f); EQ(s[2], 100000.0f); EQ(s[3], -1.0f);
    __asm__("cvtdq2pd %1, %0" : "=x"(c) : "x"(i4)); EQ(c[0], -3.0); EQ(c[1], 7.0);
    int64_t pair = ((int64_t) 5 << 32) | (uint32_t) -6;
    __asm__("cvtdq2pd %1, %0" : "=x"(c) : "m"(pair)); EQ(c[0], -6.0); EQ(c[1], 5.0);
    v4f pf = {1.5f, -0.25f, 99, 99};
    __asm__("cvtps2pd %1, %0" : "=x"(c) : "x"(pf)); EQ(c[0], 1.5); EQ(c[1], -0.25);
    v2d pd = {0.1, -2.5};
    __asm__("cvtpd2ps %1, %0" : "=x"(s) : "x"(pd)); EQ(s[0], 0.1f); EQ(s[1], -2.5f); EQ(s[2], 0.0f); EQ(s[3], 0.0f);
    v4f rf = {2.5f, 3.5f, -0.5f, 3e9f};
    v4i ri;
    __asm__("cvtps2dq %1, %0" : "=x"(ri) : "x"(rf)); EQ(ri[0], 2); EQ(ri[1], 4); EQ(ri[2], 0); EQ(ri[3], INT32_MIN);
    v2d rd = {-2.5, 1.5};
    __asm__("cvtpd2dq %1, %0" : "=x"(ri) : "x"(rd)); EQ(ri[0], -2); EQ(ri[1], 2); EQ(ri[2], 0); EQ(ri[3], 0);
    // same register in and out
    v4i same = {1, 2, 3, 4};
    __asm__("cvtdq2pd %0, %0" : "+x"(same)); memcpy(&c, &same, 16); EQ(c[0], 1.0); EQ(c[1], 2.0);
    printf(fails ? "sse-convert: %d failed\n" : "sse-convert: ok\n", fails);
    return fails != 0;
}
