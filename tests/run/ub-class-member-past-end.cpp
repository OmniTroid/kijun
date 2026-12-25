// expect: undefined: indirection through a past-the-end pointer [expr.unary.op]/1
// [basic.compound]/3: past the end of a member is not a pointer to the next one
struct S { int a, b; }; int main() { S s{1, 2}; int* p = &s.a + 1; return *p; }
