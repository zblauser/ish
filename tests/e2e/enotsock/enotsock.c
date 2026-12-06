#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
int main(void) {
    int p[2]; pipe(p);
    int fails = 0;
    if (send(p[1], "x", 1, 0) != -1 || errno != ENOTSOCK) { printf("FAIL send on pipe errno=%d\n", errno); fails++; }
    if (send(99, "x", 1, 0) != -1 || errno != EBADF) { printf("FAIL send on closed errno=%d\n", errno); fails++; }
    int v; socklen_t l = sizeof(v);
    if (getsockopt(p[0], SOL_SOCKET, SO_TYPE, &v, &l) != -1 || errno != ENOTSOCK) { printf("FAIL getsockopt errno=%d\n", errno); fails++; }
    printf(fails ? "notsock: %d failed\n" : "notsock: ok\n", fails);
    return fails != 0;
}
