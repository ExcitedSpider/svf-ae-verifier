#include "verifier.h"

int g;
int main(void)
{
    int *p = verifier_nondet_int() ? &g : 0;
    *p = 1;
    return 0;
}

// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 7 deref-store unproved ae-invalid-if-reached
