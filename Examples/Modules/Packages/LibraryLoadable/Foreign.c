/* A native Library is trusted in-process code, not a sandbox boundary. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "loadable.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int exercise(int64_t (*tick)(int64_t), bool (*enabled)(bool),
                    JetText (*say)(JetText), void (*release)(JetText), bool component_format) {
    unsigned char name[] = "Ada";
    JetText result = say((JetText){name, sizeof name - 1});
    /* The argument stays ours. The returned bytes belong to the caller
       until released by the library that allocated them. */
    name[0] = 'X';
    int valid = result.ptr && result.len == 11 &&
        memcmp(result.ptr, "hello, Ada!", result.len) == 0;
    release(result);
    if (!valid || !enabled(true) || enabled(false)) return 1;
    JetText again = say((JetText){(const uint8_t *)"Ada", 3});
    valid = again.ptr && again.len == 11 && !memcmp(again.ptr, "hello, Ada!", 11);
    int64_t answer = tick(41);
    if (valid && component_format)
        printf("%lld|true|%.*s\n", (long long)answer, (int)again.len, (const char *)again.ptr);
    release(again);
    if (!valid || answer != 42 || tick(41) != answer) return 2;
    errno = 0;
    if (say((JetText){(const uint8_t *)"\xff", 1}).ptr || errno != EILSEQ) return 3;
    if (!component_format) printf("%lld\n", (long long)answer);
    return 0;
}

#ifdef JET_LIBRARY_LOADER
/* Link with the archive for the trusted host digest routine. Dispatch every
   application function (including release) from the mapped image instead. */
static bool readable(const char *path) { return !strcmp(path, ".jet/build/loadable.jetlib"); }

int main(void) {
    loadable_library lib = {-1, NULL};
    const char *path = ".jet/build/loadable.jetlib";
    if (loadable_prepare_file(&lib, path, NULL, NULL) || errno != EACCES) return 4;
    if (!loadable_prepare_file(&lib, path, readable, NULL) || lib.image) return 5;
    int status = 6;
    if (loadable_has_export(&lib, "on_tick") && loadable_has_export(&lib, "is_enabled") &&
        loadable_has_export(&lib, "greet") && !loadable_has_export(&lib, "missing") &&
        !lib.image && loadable_open(&lib) && !dlsym(lib.image, "missing")) {
        int64_t (*tick)(int64_t) = dlsym(lib.image, "on_tick");
        bool (*enabled)(bool) = dlsym(lib.image, "is_enabled");
        JetText (*say)(JetText) = dlsym(lib.image, "greet");
        void (*release)(JetText) = dlsym(lib.image, "jet_text_free");
        if (tick && enabled && say && release) status = exercise(tick, enabled, say, release, true);
    }
    loadable_close(&lib);
    return status;
}
#else
int main(void) { return exercise(on_tick, is_enabled, greet, jet_text_free, false); }
#endif
