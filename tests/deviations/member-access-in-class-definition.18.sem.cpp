// expect: exit 4
// [expr.ref]/5, [basic.start.dynamic]/3: `s.g()` in an inline static data member's initializer, run at
// dynamic initialization after S is complete; S's constructor is trivial, so `S::s`, initialized after
// `y`, is within its lifetime from the start ([basic.life]/1)
struct S { int a; int g() { return a + 4; } static S s; static inline int y = s.g(); };
S S::s;
int main() { return S::y; }
