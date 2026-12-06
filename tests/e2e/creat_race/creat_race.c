#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void *worker(void *arg) {
    int id = (int)(long)arg;
    int d = openat(AT_FDCWD, "/tmp/creat-race", O_RDONLY | O_DIRECTORY);
    for (int i = 0; i < 5000; i++) {
        char n[32]; snprintf(n, sizeof n, "f%d", i);
        int fd = openat(d, n, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (fd < 0) { printf("thread %d: openat %s: %s\n", id, n, strerror(errno)); return (void *)1; }
        close(fd);
    }
    return 0;
}
int main(void) {
    mkdir("/tmp/creat-race", 0777);
    pthread_t t[4];
    for (long i = 0; i < 4; i++) pthread_create(&t[i], 0, worker, (void *)i);
    long bad = 0;
    for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); bad |= (long)r; }
    puts(bad ? "race FAIL" : "race ok");
    return bad;
}
