#include <wchar.h>

int main(void)
{
    wchar_t dest[3], source[2];
    source[0] = L'\0';
    wcsncpy(dest, source, 4);
    return 0;
}

// Padding writes four wide characters even though the read can stop early.
// EXPECT: line 6 store proved ae-in-bounds
// EXPECT: line 7 call-write unproved ae-out-of-bounds-if-reached
// EXPECT: line 7 call-read unproved ae-bounds-unknown
