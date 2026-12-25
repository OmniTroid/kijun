// expect: exit 4
// [expr.ref]/2, /5: `p->a` is `(*p).a`, in the definition of S
struct S { int a; static S* p; static const int n = sizeof(p->a); };
int main() { return S::n; }
