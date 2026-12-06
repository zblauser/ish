#include <math.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
static unsigned mask(const float v[4]) {
    unsigned m;
    __asm__("movups %1, %%xmm0\n\tmovmskps %%xmm0, %0" : "=r"(m) : "m"(*(const float (*)[4])v) : "xmm0");
    return m;
}
int main(void) {
    CHECK(mask((float[]){1, 2, 3, 4}) == 0x0);
    CHECK(mask((float[]){-1, 2, 3, 4}) == 0x1);
    CHECK(mask((float[]){1, -2, 3, -4}) == 0xa);
    CHECK(mask((float[]){-0.0f, 0.0f, -INFINITY, INFINITY}) == 0x5);
    CHECK(mask((float[]){-NAN, NAN, -1e-40f, 1e-40f}) == 0x5);
    CHECK(mask((float[]){-1, -2, -3, -4}) == 0xf);
    puts("movmskps ok");
    return 0;
}
