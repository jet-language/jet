#include <stddef.h>

long long jetcready_len(const char *s) {
    const char *p = s;
    while (*p) ++p;
    return (long long)(p - s);
}

/* The bytes before the NUL, folded so that a byte's position counts. */
long long jetcready_hash(const char *s) {
    unsigned long long h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) h = (h ^ *p) * 1099511628211ULL;
    return (long long)(h >> 1);
}
