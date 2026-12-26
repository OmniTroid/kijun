// expect: exit 6
// [expr.ref]/2, /5: `p->g()` in the definition of S is `(*p).g()`, a class member access in that
// definition; `S::p` is constant-initialized ([basic.start.static]/2), so it points to `S::s` when `y`
// is initialized
struct S { int a = 6; int g() { return a; } static S s; static S* p; static inline int y = p->g(); };
S S::s;
S* S::p = &S::s;
int main() { return S::y; }
