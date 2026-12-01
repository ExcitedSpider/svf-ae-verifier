#include "verifier.h"

extern int *external_pointer(void);
int main(void)
{
    *external_pointer() = 1;
    int *p = (int *)(long)verifier_nondet_int();
    return *p;
}

// AE models both the external result and the integer cast as a black-hole address.
// EXPECT: line 6 deref-store unproved ae-deref-unknown
// EXPECT: line 8 deref-load unproved ae-deref-unknown
