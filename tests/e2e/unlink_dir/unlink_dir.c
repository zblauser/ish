#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main(void) {
    rmdir("/tmp/ud");
    CHECK(mkdir("/tmp/ud", 0755) == 0);
    CHECK(unlink("/tmp/ud") == -1 && errno == EISDIR);
    CHECK(unlinkat(AT_FDCWD, "/tmp/ud", 0) == -1 && errno == EISDIR);
    CHECK(unlinkat(AT_FDCWD, "/tmp/ud", AT_REMOVEDIR) == 0);
    CHECK(unlink("/tmp/ud") == -1 && errno == ENOENT);
    puts("unlink dir ok");
    return 0;
}
