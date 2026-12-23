#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
    int count;
    if (scanf("%d", &count) != 1 || mkdir("renames.d", 0755) != 0) return 1;
    char from[64], to[64];
    for (int i = 0; i < count; i++) {
        snprintf(from, sizeof from, "renames.d/new-%d", i);
        int fd = open(from, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0 || close(fd) != 0) return 1;
    }
    for (int i = 0; i < count; i++) {
        snprintf(from, sizeof from, "renames.d/new-%d", i);
        snprintf(to, sizeof to, "renames.d/done-%d", i);
        if (rename(from, to) != 0) return 1;
    }
    DIR *dir = opendir("renames.d");
    if (dir == NULL) return 1;
    int renamed = 0;
    for (struct dirent *entry; (entry = readdir(dir)) != NULL;) renamed += strncmp(entry->d_name, "done-", 5) == 0;
    closedir(dir);
    for (int i = 0; i < count; i++) {
        snprintf(to, sizeof to, "renames.d/done-%d", i);
        if (unlink(to) != 0) return 1;
    }
    if (rmdir("renames.d") != 0) return 1;
    printf("%d renamed\n", renamed);
    return 0;
}
