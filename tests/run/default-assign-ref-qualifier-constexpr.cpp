// expect: exit 0
// [dcl.fct.def.default]/3, [dcl.constexpr]/2: the `&`-qualified defaulted operator declared constexpr runs in a constant
// expression ([expr.const.core]/2; S89)
struct S { int v; constexpr S& operator=(const S&) & = default; };
constexpr int f() { S a{1}, b{2}; a = b; return a.v; }
static_assert(f() == 2);
int main() { return 0; }
