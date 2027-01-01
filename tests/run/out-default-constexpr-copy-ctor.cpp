// expect: exit 4
// [dcl.fct.def.default]/3, [dcl.constexpr]/1: a constexpr copy constructor explicitly defaulted after its first declaration
// copies in constant expressions (S86)
struct S { int x; constexpr S() : x(4) {} constexpr S(const S&); };
constexpr S::S(const S&) = default;
constexpr S a;
constexpr S b(a);
static_assert(b.x == 4);
int main() { return b.x; }
