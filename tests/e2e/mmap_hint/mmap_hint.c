#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main(void) {
    char *a = mmap(0, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(a != MAP_FAILED);
    memset(a, 'x', 0x4000);
    char *b = mmap(a + 0x1000, 0x2000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(b != MAP_FAILED);
    CHECK(b + 0x2000 <= a || b >= a + 0x4000);
    for (int i = 0; i < 0x4000; i++)
        CHECK(a[i] == 'x');
    char *c = mmap(a + 0x1000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    CHECK(c == a + 0x1000 && c[0] == 0 && a[0] == 'x');
    puts("mmap hint ok");
    return 0;
}
