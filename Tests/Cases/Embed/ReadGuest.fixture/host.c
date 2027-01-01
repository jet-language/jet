#include "guest.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    guest_Module module;
    const char *other[] = {"FS.Write"};
    const guest_Authority denied = {other, 1};
    const char prefix[] = "Jet.LibraryEffectNotGranted: FS.Read";
    const char *error = guest_load(denied, &module);
    if (!error || strncmp(error, prefix, sizeof(prefix) - 1)) return 1;
    if (module.size || module.version) return 2;
    puts("denied before call: FS.Read");

    const char *rights[] = {"FS.Read"};
    const guest_Authority allowed = {rights, 1};
    if (guest_load(allowed, &module)) return 3;
    if (module.version() != 1 || module.size() != 5) return 4;
    if (!guest_load(denied, &module) || module.size || module.version) return 5;
    return 0;
}
