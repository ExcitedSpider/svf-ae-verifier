#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

extern const char format[];
extern const wchar_t wide_format[];
extern va_list args, wide_args;

int main(void)
{
    char dst[4];
    wchar_t wide[4];
    snprintf(dst, 4, format, 1);
    snprintf(dst, 5, format, 1);
    swprintf(wide, 4, wide_format, 1);
    swprintf(wide, 5, wide_format, 1);
    vsnprintf(dst, 5, format, args);
    vswprintf(wide, 5, wide_format, wide_args);
    return 0;
}

// EXPECT: line 13 call-write proved ae-in-bounds
// EXPECT: line 14 call-write unproved ae-bounds-unknown
// EXPECT: line 15 call-write proved ae-in-bounds
// EXPECT: line 16 call-write unproved ae-bounds-unknown
// EXPECT: line 17 call-write unproved ae-bounds-unknown
// EXPECT: line 18 call-write unproved ae-bounds-unknown
