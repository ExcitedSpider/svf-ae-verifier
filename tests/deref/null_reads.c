#include "verifier.h"
#include <string.h>

int main(void)
{
    char src[2], dst[2];
    src[0] = 0;
    char *p = verifier_nondet_int() ? src : 0;
    strcpy(dst, p);
    return *p;
}

// EXPECT: line 7 deref-store proved ae-valid-target
// EXPECT: line 9 deref-call-read unproved ae-invalid-if-reached
// EXPECT: line 9 deref-call-write proved ae-valid-target
// EXPECT: line 10 deref-load unproved ae-invalid-if-reached
