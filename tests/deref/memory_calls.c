#include <stdlib.h>
#include <string.h>

int main(void)
{
    char dst[8];
    char *p = malloc(8);
    memcpy(dst, "abc", 4);
    memset((char *)0, 0, 1);
    free(p);
    strcpy(p, "abc");
    return 0;
}

// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 0 deref-store proved ae-valid-target
// EXPECT: line 8 deref-call-write proved ae-valid-target
// EXPECT: line 8 deref-call-read proved ae-valid-target
// EXPECT: line 9 deref-call-write unproved ae-invalid-if-reached
// EXPECT: line 11 deref-call-write unproved ae-freed-if-reached
// EXPECT: line 11 deref-call-read proved ae-valid-target
