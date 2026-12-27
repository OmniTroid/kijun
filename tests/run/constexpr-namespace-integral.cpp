// expect: exit 42
// [dcl.constexpr]/6, [expr.const.init]/5, /6, /7: constexpr variables of integer, bool and enumeration type at
// namespace scope are const, constant-initialized and usable in constant expressions: in other constexpr
// initializers, a bit-field width, an enumerator, a case label and a const static data member's initializer
constexpr int a = 3;
constexpr bool b = a > 2;
enum E { x, y };
constexpr E e = y;
constexpr long l{a * 2};
constexpr unsigned u = 7u;
constexpr int c = a + l + e + b;      // 3 + 6 + 1 + 1
struct W { int f : a; static const int n = c + 1; };
enum F { q = c + u };                 // 18
int main() {
  W w{};
  w.f = 3;
  switch (q) { case c + u: return W::n + q + w.f + 9; }   // 12 + 18 + 3 + 9
  return 0;
}
