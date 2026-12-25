// expect: exit 1
// [expr.eq]/5, [expr.type]/5: the qualification conversion gives `const int S::*` and `int S::*` a
// composite pointer type, `const int S::*`
struct S { int x; };
int main() { const int S::* p = &S::x; int S::* q = &S::x; return p == q; }
