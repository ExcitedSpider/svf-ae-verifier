#include "verifier.h"

int g;
int main(void)
{
    g = 1;
    int *q = malloc(sizeof *q);
    if (q) {
        *q = 2;
        free(q);
    }
    int *n = 0;
    if (verifier_nondet_int())
        *n = 3;
    return *q;
}

// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 6 deref-store proved ae-valid-target
// EXPECT: line 9 deref-store proved ae-valid-target
// EXPECT: line 14 deref-store unproved ae-invalid-if-reached
// EXPECT: line 15 deref-load unproved ae-freed-if-reached
