// expect: exit 7
// [dcl.fct.def.default]/3, [dcl.constexpr]/1: a constexpr copy assignment operator explicitly defaulted after its first
// declaration assigns in constant expressions (S86)
struct S { int x = 6; constexpr S& operator=(const S&); };
constexpr S& S::operator=(const S&) = default;
constexpr int f() { S a, b; a.x = 7; b = a; return b.x; }
static_assert(f() == 7);
int main() { return f(); }
