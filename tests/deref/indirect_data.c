#include "verifier.h"

int g;
static void function(void) {}
int main(void)
{
    void (*fp)(void) = (void (*)(void))&g;
    if (verifier_nondet_int())
        fp();
    fp = verifier_nondet_int() ? function : (void (*)(void))&g;
    fp();
    return 0;
}

// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 9 deref-indirect-call unproved ae-non-function-if-reached
// EXPECT: line 11 deref-indirect-call unproved ae-non-function-if-reached
