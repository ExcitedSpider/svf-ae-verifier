#include "verifier.h"
#include <stdint.h>

int main(void)
{
    union { uintptr_t bits; int *pointer; } value;
    value.bits = verifier_nondet_uint();
    return *value.pointer;
}

// Reading the integer representation yields an interval with no address set.
// EXPECT: line 7 deref-store proved ae-valid-target
// EXPECT: line 8 deref-load proved ae-valid-target
// EXPECT: line 8 deref-load unproved ae-object-unknown
