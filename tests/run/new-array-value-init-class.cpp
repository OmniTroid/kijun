// expect: exit 7
// [expr.new]/24, [dcl.init.general]/8.2 (S64): `()` value-initializes each element: a class without a user-provided
// default constructor zero-initialized, then its default member initializers
struct S { int a; int b = 7; };
int main() { int n = 2; S* p = new S[n](); int v = p[1].a + p[1].b + p[0].a; delete[] p; return v; }
