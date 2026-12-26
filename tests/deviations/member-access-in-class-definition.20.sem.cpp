// expect: exit 22
// [class.virtual]/1, /2, [expr.call]/2: `S::f` overrides the virtual `B::f`, as its record says at its
// point of declaration, so `s.f()` and `p->f()` in the definition of S are virtual calls, run once S is
// complete; S's implicit default constructor is constexpr ([class.default.ctor]/4), so `S::s` is
// constant-initialized
struct B { virtual int f() { return 1; } };
struct S : B { int f() override { return 2; } static S s; static S* p; static inline int x = s.f(); static inline int y = p->f(); };
S S::s;
S* S::p = &S::s;
int main() { return S::x * 10 + S::y; }
