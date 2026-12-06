#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/eventfd.h>
int main(void) {
    int fails = 0;
    uint64_t v;
    int fd = eventfd(3, EFD_CLOEXEC | EFD_SEMAPHORE | EFD_NONBLOCK);
    if (fd < 0) { printf("FAIL create errno=%d\n", errno); return 1; }
    if (!(fcntl(fd, F_GETFD) & FD_CLOEXEC)) { printf("FAIL cloexec\n"); fails++; }
    for (int i = 0; i < 3; i++)
        if (read(fd, &v, 8) != 8 || v != 1) { printf("FAIL sem read %d v=%llu\n", i, (unsigned long long) v); fails++; }
    if (read(fd, &v, 8) != -1 || errno != EAGAIN) { printf("FAIL sem empty\n"); fails++; }
    v = 2; write(fd, &v, 8);
    if (read(fd, &v, 8) != 8 || v != 1) { printf("FAIL sem after write\n"); fails++; }
    close(fd);
    fd = eventfd(5, EFD_NONBLOCK);
    if (read(fd, &v, 8) != 8 || v != 5) { printf("FAIL plain read v=%llu\n", (unsigned long long) v); fails++; }
    if (read(fd, &v, 8) != -1 || errno != EAGAIN) { printf("FAIL plain empty\n"); fails++; }
    if (eventfd(0, 0x100) != -1 || errno != EINVAL) { printf("FAIL bad flag\n"); fails++; }
    printf(fails ? "eventfd: %d failed\n" : "eventfd: ok\n", fails);
    return fails != 0;
}
