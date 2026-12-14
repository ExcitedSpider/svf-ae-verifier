typedef __SIZE_TYPE__ size_t;
typedef __WCHAR_TYPE__ wchar_t;

// The fixture declares the routines itself, with a pointer in place of
// va_list. AArch64 passes va_list as a struct by value, so a real va_list
// argument would add a memcpy site at the call on that target only.
int snprintf(char *, size_t, const char *, ...);
int swprintf(wchar_t *, size_t, const wchar_t *, ...);
int vsnprintf(char *, size_t, const char *, void *);
int vswprintf(wchar_t *, size_t, const wchar_t *, void *);

extern const char format[];
extern const wchar_t wide_format[];
extern char args[], wide_args[];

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

// EXPECT: line 20 call-write proved ae-in-bounds
// EXPECT: line 21 call-write unproved ae-bounds-unknown
// EXPECT: line 22 call-write proved ae-in-bounds
// EXPECT: line 23 call-write unproved ae-bounds-unknown
// EXPECT: line 24 call-write unproved ae-bounds-unknown
// EXPECT: line 25 call-write unproved ae-bounds-unknown
