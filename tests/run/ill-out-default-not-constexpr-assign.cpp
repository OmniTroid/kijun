// expect: ill-formed: line 6: the condition of the static_assert-declaration is not a constant expression: it invokes a non-constexpr function ([expr.const.core]/2) ([dcl.pre]/13)
// [dcl.fct.def.default]/3's note (MODEL.md 9.2's S86 [I]): a copy assignment operator explicitly defaulted after its first declaration without constexpr is not a constexpr function (S86)
struct S { int x = 6; S& operator=(const S&); };
S& S::operator=(const S&) = default;
constexpr int f() { S a, b; a.x = 7; b = a; return b.x; }
static_assert(f() == 7);
int main() { return 0; }
