// expect: exit 12
// [expr.new]/24, [dcl.init.general]/6.2 (S64): default-initialized elements of a class with default member initializers
struct S { int a = 5; int b = 1; };
int main() { int n = 2; S* p = new S[n]; int v = p[0].a + p[1].a + p[0].b + p[1].b; delete[] p; S* q = new S[1]; v += q[0].b - 1; delete[] q; return v; }
