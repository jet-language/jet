#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
    int count;
    if (scanf("%d", &count) != 1 || mkdir("small-files.d", 0755) != 0) return 1;
    char path[64], text[64];
    for (int i = 0; i < count; i++) {
        snprintf(path, sizeof path, "small-files.d/%d", i);
        int length = snprintf(text, sizeof text, "record %d\n", i);
        int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0 || write(fd, text, (size_t)length) != length || close(fd) != 0) return 1;
    }
    long total = 0;
    for (int i = 0; i < count; i++) {
        snprintf(path, sizeof path, "small-files.d/%d", i);
        int fd = open(path, O_RDONLY);
        if (fd < 0) return 1;
        ssize_t n;
        while ((n = read(fd, text, sizeof text)) > 0) total += n;
        if (n < 0 || close(fd) != 0 || unlink(path) != 0) return 1;
    }
    if (rmdir("small-files.d") != 0) return 1;
    printf("%d files, %ld bytes\n", count, total);
    return 0;
}
