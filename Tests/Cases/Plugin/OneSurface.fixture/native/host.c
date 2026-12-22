/* The native host. It prints the same lines as ../main.jet, the Component one.
   A native library is trusted in-process code: a stop in it ends the process.
   fork() here is only the operating system's process isolation, so this host
   can see the stop and go on calling the library it still has open. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#define JET_LIBRARY_LOADER
#include "surface.h"
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

static const char *PATH = ".jet/build/surface.jetlib";
static bool no_right(const char *path) { (void)path; return false; }
static bool readable(const char *path) { return !strcmp(path, PATH); }
#define CHECK(ok) do { if (!(ok)) { fprintf(stderr, "host.c:%d: %s\n", __LINE__, #ok); return 1; } } while (0)

/* Is any of the library's image mapped into this process? */
static bool mapped(void) {
    char line[512]; bool found = false; FILE *maps = fopen("/proc/self/maps", "r");
    while (maps && fgets(line, sizeof line, maps)) found |= strstr(line, "memfd:jetlib") != NULL;
    if (maps) fclose(maps);
    return found;
}

typedef struct {
    int64_t (*tick)(int64_t);
    bool (*enabled)(bool);
    JetText (*greet)(JetText);
    int64_t (*share)(int64_t, int64_t);
    void (*release)(JetText);
} Surface;

static void calls(const Surface *s, int round, const char *when, bool flag) {
    JetText text = s->greet((JetText){(const uint8_t *)"Ada", 3});
    printf("load %d, %s calls: %lld %s %.*s %lld\n", round, when, (long long)s->tick(41),
           s->enabled(flag) ? "true" : "false", (int)text.len, (const char *)text.ptr, (long long)s->share(84, 2));
    s->release(text);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    surface_library lib = {-1, NULL};
    CHECK(!surface_prepare_file(&lib, PATH, no_right, NULL) && errno == EACCES && lib.fd == -1);
    puts("no read right: denied at load");
    CHECK(surface_prepare_file(&lib, PATH, readable, NULL));
    CHECK(!surface_has_export(&lib, "missing"));
    puts("missing export: refused at load");
    CHECK(surface_has_export(&lib, "tick") && surface_has_export(&lib, "enabled") &&
          surface_has_export(&lib, "greet") && surface_has_export(&lib, "share"));
    CHECK(!lib.image && !mapped());
    puts("prepared: four exports, no code run");
    surface_close(&lib);
    for (int round = 1; round <= 2; ++round) {
        CHECK(surface_prepare_file(&lib, PATH, readable, NULL) && surface_open(&lib) && mapped());
        Surface s = {dlsym(lib.image, "tick"), dlsym(lib.image, "enabled"), dlsym(lib.image, "greet"),
                     dlsym(lib.image, "share"), dlsym(lib.image, "jet_text_free")};
        CHECK(s.tick && s.enabled && s.greet && s.share && s.release);
        calls(&s, round, "first", true);
        pid_t child = fork(); int status = 0;
        if (child == 0) { s.share(1, 0); _exit(0); }
        CHECK(child > 0 && waitpid(child, &status, 0) == child && !(WIFEXITED(status) && WEXITSTATUS(status) == 0));
        puts("share by zero: failed in share");
        calls(&s, round, "repeated", false);
        surface_close(&lib);
        CHECK(!lib.image && lib.fd == -1 && !mapped());
        printf("load %d: released\n", round);
    }
    return 0;
}
