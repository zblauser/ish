#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
static int fails;
static int ready[2], done[2];
static long tid;
// reports its id, then waits until main is done with it, so nothing is left blocked at exit
static void *worker(void *arg) { char c; tid = syscall(SYS_gettid); write(ready[1], "x", 1); read(done[0], &c, 1); return arg; }
int main(void) {
    char name[32] = {0}, path[64];
    pthread_t t;
    pipe(ready);
    pipe(done);
    pthread_create(&t, NULL, worker, NULL);
    read(ready[0], name, 1);
    int r = pthread_setname_np(t, "audio-thread");
    if (r != 0) { printf("FAIL setname %d\n", r); fails++; }
    // what pthread_getname_np reads
    snprintf(path, sizeof(path), "/proc/self/task/%ld/comm", tid);
    memset(name, 0, sizeof(name));
    int fd = open(path, O_RDONLY);
    if (fd < 0 || read(fd, name, sizeof(name) - 1) < 0 || strcmp(name, "audio-thread\n") != 0) { printf("FAIL getname '%s'\n", name); fails++; }
    if (fd >= 0) close(fd);
    if (pthread_setname_np(t, "a-name-longer-than-15") == 0) { printf("FAIL long name accepted\n"); fails++; }
    // the main thread through /proc/self/comm, truncated to 15 bytes like Linux
    FILE *f = fopen("/proc/self/comm", "w");
    if (f != NULL) { fputs("main-0123456789abc\n", f); fclose(f); } else { printf("FAIL open comm\n"); fails++; }
    prctl(PR_GET_NAME, name);
    if (strcmp(name, "main-0123456789") != 0) { printf("FAIL truncate '%s'\n", name); fails++; }
    // every thread shows up under /proc/self/task, not only the main one
    DIR *d = opendir("/proc/self/task");
    int n = 0;
    struct dirent *e;
    while (d && (e = readdir(d)))
        if (e->d_name[0] != '.')
            n++;
    if (d) closedir(d);
    if (n != 2) { printf("FAIL /proc/self/task has %d threads\n", n); fails++; }
    write(done[1], "x", 1);
    pthread_join(t, NULL);
    printf(fails ? "thread-name: %d failed\n" : "thread-name: ok\n", fails);
    return fails != 0;
}
