#include "point.h"
#include <stdio.h>

int main(void) {
    Point p = {.x = 3, .y = 5};
    if (score(p, 10) != 35) return 1;
    p.x = p.y - 1;
    p.y = 2;
    if (p.x != 4 || p.y != 2) return 2;
    printf("%lld\n", (long long)score(p, 10));
    return 0;
}
