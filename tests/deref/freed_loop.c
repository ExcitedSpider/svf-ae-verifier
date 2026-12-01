#include "verifier.h"

int main(void)
{
    for (int i = 0; i < 4; ++i) {
        int *p = malloc(sizeof *p);
        *p = 1;
        free(p);
    }
    return 0;
}

// EXPECT: line 7 deref-store unproved ae-freed-if-reached
