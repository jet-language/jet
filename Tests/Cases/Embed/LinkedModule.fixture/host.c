#include "jet.h"
#include <stdio.h>

int main(void) {
    jet_Module module;
    const jet_Authority authority = {NULL, 0};
    const char *error = jet_load(authority, &module);
    if (error) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    if (!module.positive(1.25) || module.positive(-1.25)) return 2;
    if (module.weight(true) != 1.5 || module.weight(false) != 0.0) return 3;
    printf("%lld\n", (long long)module.set_flag(40));
    return 0;
}
