int main(void)
{
    int *p;
    return *p;
}

// mem2reg leaves an undef pointer, modelled by AE as a black-hole address.
// EXPECT: line 4 deref-load unproved ae-deref-unknown
