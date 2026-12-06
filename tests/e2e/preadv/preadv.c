#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main(void) {
    int fd = open("/tmp/pv", O_RDWR | O_CREAT | O_TRUNC, 0644);
    CHECK(fd >= 0);
    CHECK(write(fd, "0123456789", 10) == 10);
    char a[] = "ab", b[] = "cde";
    struct iovec w[2] = {{a, 2}, {b, 3}};
    CHECK(pwritev(fd, w, 2, 3) == 5);
    CHECK(lseek(fd, 0, SEEK_CUR) == 10);
    char x[4] = {0}, y[8] = {0};
    struct iovec r[2] = {{x, 3}, {y, 7}};
    CHECK(preadv(fd, r, 2, 1) == 9);
    CHECK(memcmp(x, "12a", 3) == 0 && memcmp(y, "bcde89", 6) == 0);
    CHECK(lseek(fd, 0, SEEK_CUR) == 10);
    CHECK(preadv(fd, r, 2, 10) == 0);
    CHECK(preadv(fd, r, 2, -1) == -1 && errno == EINVAL);
    int p[2]; CHECK(pipe(p) == 0);
    CHECK(write(p[1], "z", 1) == 1);
    CHECK(preadv(p[0], r, 2, 0) == -1 && errno == ESPIPE);
    CHECK(pwritev(p[1], w, 2, 0) == -1 && errno == ESPIPE);
    CHECK(pread(p[0], x, 1, 0) == -1 && errno == ESPIPE);
    CHECK(preadv(99, r, 2, 0) == -1 && errno == EBADF);
    puts("preadv/pwritev ok");
    return 0;
}
