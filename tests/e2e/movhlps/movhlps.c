#include <stdio.h>
static int fails;
#define EQ(a, b) do { if ((a) != (b)) { printf("FAIL line %d: %s\n", __LINE__, #a " == " #b); fails++; } } while (0)
typedef float v4f __attribute__((vector_size(16)));
int main(void) {
    v4f a = {1, 2, 3, 4}, b = {5, 6, 7, 8}, r;
    // 0f 12 and 0f 16 with a register operand are movhlps and movlhps, not movlps and movhps
    r = a; __asm__("movhlps %1, %0" : "+x"(r) : "x"(b)); EQ(r[0], 7); EQ(r[1], 8); EQ(r[2], 3); EQ(r[3], 4);
    r = a; __asm__("movhlps %0, %0" : "+x"(r)); EQ(r[0], 3); EQ(r[1], 4); EQ(r[2], 3); EQ(r[3], 4);
    r = a; __asm__("movlhps %1, %0" : "+x"(r) : "x"(b)); EQ(r[0], 1); EQ(r[1], 2); EQ(r[2], 5); EQ(r[3], 6);
    r = a; __asm__("movlps %1, %0" : "+x"(r) : "m"(b)); EQ(r[0], 5); EQ(r[1], 6); EQ(r[2], 3); EQ(r[3], 4);
    r = a; __asm__("movhps %1, %0" : "+x"(r) : "m"(b)); EQ(r[0], 1); EQ(r[1], 2); EQ(r[2], 5); EQ(r[3], 6);
    printf(fails ? "movhlps: %d failed\n" : "movhlps: ok\n", fails);
    return fails != 0;
}
