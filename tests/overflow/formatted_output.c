#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

extern const char format[];
extern const wchar_t wide_format[];

static void output(int value, ...)
{
    char dst[4];
    wchar_t wide[4];
    va_list args;
    snprintf(dst, 4, format, value);
    snprintf(dst, 5, format, value);
    swprintf(wide, 4, wide_format, value);
    swprintf(wide, 5, wide_format, value);
    va_start(args, value);
    vsnprintf(dst, 5, format, args);
    va_end(args);
    va_start(args, value);
    vswprintf(wide, 5, wide_format, args);
    va_end(args);
}

int main(void)
{
    output(1, 2);
    return 0;
}

// EXPECT: line 13 call-write proved ae-in-bounds
// EXPECT: line 14 call-write unproved ae-bounds-unknown
// EXPECT: line 15 call-write proved ae-in-bounds
// EXPECT: line 16 call-write unproved ae-bounds-unknown
// EXPECT: line 18 call-write unproved ae-bounds-unknown
// EXPECT: line 21 call-write unproved ae-bounds-unknown
