#include "verifier.h"

static void f(void) {}
int main(void)
{
    void (*volatile fp)(void) = f;
    fp();
    void (*maybe)(void) = verifier_nondet_int() ? f : 0;
    maybe();
    return 0;
}

// EXPECT: line 6 deref-store proved ae-valid-target
// EXPECT: line 7 deref-load proved ae-valid-target
// EXPECT: line 7 deref-indirect-call proved ae-valid-target
// EXPECT: line 9 deref-indirect-call unproved ae-invalid-if-reached
