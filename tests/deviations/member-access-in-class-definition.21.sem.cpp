// expect: exit 134
// [over.match.funcs.general]/4, [dcl.init.ref]/5, [over.ics.rank]/3.2.6: in the definition of S,
// `s.f()` selects `f() &`, `f() &&` not being viable for the lvalue `s`; `s.g()` the non-const `g`, a
// better binding than the const one's, and `cs.g()` the const one (an rvalue of S, for which `f() &&`
// would be selected, needs an rvalue reference type, outside the subset)
struct S { int f() & { return 1; } int f() && { return 2; } int g() { return 3; } int g() const { return 4; }
  static S s; static const S cs;
  static inline int x = s.f() * 100 + s.g() * 10 + cs.g(); };
S S::s;
const S S::cs{};
int main() { return S::x; }
