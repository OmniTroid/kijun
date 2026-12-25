// expect: unspecified: relational comparison of pointers not ordered by [expr.rel]/4
// [expr.rel]/4: past the end of one member and another member, at different addresses, are not ordered
struct S { char a[1]; int b; }; int main() { S s{}; return (void*)(s.a + 1) < (void*)&s.b; }
