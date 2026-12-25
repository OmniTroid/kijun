// expect: exit 7
// [expr.ref]/5; [basic.start.dynamic]/1, /3: `v` is inline, so its initialization is partially-ordered
// and is sequenced before that of `S::s`, ordered and defined after it, which is dynamic: `v` reads the
// zero-initialized `S::s.a` ([basic.start.static]/2), then `S::s.a` becomes 7
int f() { return 7; }
struct S { int a; static S s; static inline int v = S::s.a; };
S S::s = {f()};
int main() { return S::v * 10 + S::s.a; }
