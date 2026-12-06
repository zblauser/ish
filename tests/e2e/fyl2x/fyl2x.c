#include <math.h>
#include <stdio.h>
static int fails;
#define NEAR(a, b) do { long double x_ = (a), y_ = (b); if (!(x_ == y_ || fabsl(x_ - y_) < 1e-12L)) { printf("FAIL line %d: %s = %Lg, want %Lg\n", __LINE__, #a, x_, y_); fails++; } } while (0)
// st(1) * log2(st(0)), the x87 instruction behind many libcs' log, log2 and log10
static long double fyl2x(long double y, long double x) {
    long double r;
    __asm__("fyl2x" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
    return r;
}
int main(void) {
    // exact powers of two used to take about 16k rounds each
    NEAR(fyl2x(1, 1), 0);
    NEAR(fyl2x(1, 0.25L), -2);
    NEAR(fyl2x(1, 1024), 10);
    NEAR(fyl2x(1, 0x1p-12L), -12);
    NEAR(fyl2x(1, 2), 1);
    NEAR(fyl2x(1, 3), 1.5849625007211561815L);
    NEAR(fyl2x(2, 0.5L), -2);
    // infinity used to loop forever, and zero gave NaN
    NEAR(fyl2x(1, INFINITY), INFINITY);
    NEAR(fyl2x(1, 0), -INFINITY);
    NEAR(fyl2x(-1, 0), INFINITY);
    if (!isnan(fyl2x(1, -1))) { printf("FAIL log2(-1) is not NaN\n"); fails++; }
    if (!isnan(fyl2x(1, NAN))) { printf("FAIL log2(NaN) is not NaN\n"); fails++; }
    printf(fails ? "fyl2x: %d failed\n" : "fyl2x: ok\n", fails);
    return fails != 0;
}
