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
    if (verifier_nondet_int())
        *(int *)0 = 3;
    return *q;
}

// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 6 deref-store proved ae-valid-target
// EXPECT: line 9 deref-store proved ae-valid-target
// EXPECT: line 13 deref-store unproved ae-invalid-if-reached
// EXPECT: line 14 deref-load unproved ae-freed-if-reached
