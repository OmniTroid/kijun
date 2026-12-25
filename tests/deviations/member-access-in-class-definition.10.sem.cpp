// expect: exit 14
// [expr.ref]/5: `S::s.a` and `s.a` in an inline static data member's initializer, which runs at
// dynamic initialization, after S is complete ([class.static.data]/4); `S::s` is constant-initialized,
// so its value is there before any dynamic initialization ([basic.start.static]/2)
struct S { int a; static S s; static inline int v = S::s.a + s.a; };
S S::s = {7};
int main() { return S::v; }
