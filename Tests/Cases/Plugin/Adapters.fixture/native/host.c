#include "calc.h"
#include <stdio.h>

/* The native guest calls back into its host, which re-enters the guest. */
int64_t adapter_host_add(int64_t a, int64_t b) {
    return add(a, b);
}

int main(void) {
    int64_t first = add(20, 22);
    int64_t again = add(40, 60);
    if (nested(20, 22) != first) return 1;
    printf("native: %lld %lld\n", (long long)first, (long long)again);
    return 0;
}
