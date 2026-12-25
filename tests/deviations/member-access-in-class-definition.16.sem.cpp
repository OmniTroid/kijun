// expect: exit 9
// [expr.ref]/2, /5: `p->a` in an inline static data member's initializer, run at dynamic
// initialization ([basic.start.dynamic]/3), after S is complete and `S::p` constant-initialized
struct S { int a; static S* p; static inline int v = p->a; };
S t = {9};
S* S::p = &t;
int main() { return S::v; }
