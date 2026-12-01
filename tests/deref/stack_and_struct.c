struct S { int x, f; };

int main(void)
{
    int a[2];
    struct S s;
    struct S *p = &s;
    a[1] = 7;
    p->f = a[1];
    return p->f;
}

// EXPECT: line 8 deref-store proved ae-valid-target
// EXPECT: line 9 deref-load proved ae-valid-target
// EXPECT: line 9 deref-store proved ae-valid-target
// EXPECT: line 10 deref-load proved ae-valid-target
