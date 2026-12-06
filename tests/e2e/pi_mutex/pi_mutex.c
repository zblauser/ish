#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static pthread_mutex_t m;
static long counter;
enum { THREADS = 4, ITERS = 20000 };
static void *worker(void *arg) {
    for (int i = 0; i < ITERS; i++) {
        pthread_mutex_lock(&m);
        long c = counter;
        if (i % 97 == 0) sched_yield();
        counter = c + 1;
        pthread_mutex_unlock(&m);
    }
    return arg;
}
static void *holder(void *arg) {
    pthread_mutex_lock(&m);
    usleep(300000);
    pthread_mutex_unlock(&m);
    return arg;
}
int main(void) {
    int fails = 0;
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    int r = pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_INHERIT);
    if (r != 0) { printf("FAIL setprotocol %d\n", r); return 1; }
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(&m, &a);

    pthread_t t[THREADS];
    for (int i = 0; i < THREADS; i++) pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < THREADS; i++) pthread_join(t[i], NULL);
    if (counter != THREADS * ITERS) { printf("FAIL counter %ld\n", counter); fails++; }

    if (pthread_mutex_lock(&m) != 0) { printf("FAIL lock\n"); fails++; }
    if ((r = pthread_mutex_lock(&m)) != EDEADLK) { printf("FAIL relock %d\n", r); fails++; }
    pthread_mutex_unlock(&m);
    if ((r = pthread_mutex_unlock(&m)) != EPERM) { printf("FAIL unlock unowned %d\n", r); fails++; }

    pthread_t h;
    pthread_create(&h, NULL, holder, NULL);
    usleep(50000);
    if ((r = pthread_mutex_trylock(&m)) != EBUSY) { printf("FAIL trylock %d\n", r); fails++; }
    struct timespec dl;
    clock_gettime(CLOCK_REALTIME, &dl);
    dl.tv_nsec += 50000000;
    if (dl.tv_nsec >= 1000000000) { dl.tv_sec++; dl.tv_nsec -= 1000000000; }
    if ((r = pthread_mutex_timedlock(&m, &dl)) != ETIMEDOUT) { printf("FAIL timedlock %d\n", r); fails++; }
    if ((r = pthread_mutex_lock(&m)) != 0) { printf("FAIL lock after holder %d\n", r); fails++; }
    pthread_mutex_unlock(&m);
    pthread_join(h, NULL);
    printf(fails ? "pi mutex: %d failed\n" : "pi mutex: ok\n", fails);
    return fails != 0;
}
