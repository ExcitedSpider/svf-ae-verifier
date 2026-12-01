static int *dangling(void)
{
    int local;
    return &local;
}

int main(void)
{
    return *dangling();
}

// AE retains the stack object after the allocating function returns.
// EXPECT: line 9 deref-load proved ae-valid-target
