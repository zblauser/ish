#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
// integer math only: floating point here would pull in SSE that this branch doesn't touch
static long long now_ms(clockid_t c) { struct timespec t; clock_gettime(c, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
int main(void) {
    int fails = 0;
    struct { long sec, nsec; } req = {0, 100000000}, rem;
    long long t = now_ms(CLOCK_MONOTONIC);
    // the 32-bit syscall, so this doesn't depend on what libc picks
    long r = syscall(267, CLOCK_MONOTONIC, 0, &req, &rem);
    long long dt = now_ms(CLOCK_MONOTONIC) - t;
    if (r != 0 || dt < 99 || dt > 500) { printf("FAIL relative r=%ld dt=%lldms\n", r, dt); fails++; }
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    req.sec = ts.tv_sec; req.nsec = ts.tv_nsec + 150000000;
    if (req.nsec >= 1000000000) { req.sec++; req.nsec -= 1000000000; }
    t = now_ms(CLOCK_REALTIME);
    r = syscall(267, CLOCK_REALTIME, 1, &req, NULL);
    dt = now_ms(CLOCK_REALTIME) - t;
    if (r != 0 || dt < 140 || dt > 500) { printf("FAIL absolute r=%ld dt=%lldms\n", r, dt); fails++; }
    req.sec = 1; req.nsec = 0;   // long past
    t = now_ms(CLOCK_MONOTONIC);
    r = syscall(267, CLOCK_MONOTONIC, 1, &req, NULL);
    if (r != 0 || now_ms(CLOCK_MONOTONIC) - t > 50) { printf("FAIL past r=%ld\n", r); fails++; }
    req.nsec = 1000000000;
    r = syscall(267, CLOCK_MONOTONIC, 1, &req, NULL);
    if (r != -1 || errno != EINVAL) { printf("FAIL einval r=%ld errno=%d\n", r, errno); fails++; }
    r = syscall(267, 99, 0, &req, NULL);
    if (r != -1 || errno != EINVAL) { printf("FAIL clock r=%ld errno=%d\n", r, errno); fails++; }
    printf(fails ? "clock_nanosleep: %d failed\n" : "clock_nanosleep: ok\n", fails);
    return fails != 0;
}
