#include <string.h>
#include <wchar.h>

int main(void)
{
    char narrow[1];
    wchar_t wide[1];
    narrow[0] = 0;
    wide[0] = 0;
    size_t n = strlen(narrow);
    return n + wcslen(wide);
}

// EXPECT: line 8 store proved ae-in-bounds
// EXPECT: line 9 store proved ae-in-bounds
// EXPECT: line 10 call-read unproved ae-length-unknown
// EXPECT: line 11 call-read unproved ae-length-unknown
