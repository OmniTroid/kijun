// expect: exit 30
// [dcl.constexpr]/6, [expr.const.init]/7: constexpr variables at block scope, automatic and static
// ([dcl.stc]/4), initialized by `=`, braces and parentheses, usable in constant expressions there
int main() {
  constexpr int a = 3;
  static constexpr int s = a * 2;
  constexpr long l{a};
  constexpr int p(a + 1);
  constexpr bool t = s > l;
  enum E { e1 = s + p };              // 10
  struct B { int f : p; };
  B b{};
  b.f = 5;
  switch (e1) { case a + s + 1: return e1 + s + l + p + t + b.f + 1; }   // 10 + 6 + 3 + 4 + 1 + 5 + 1
  return 0;
}
