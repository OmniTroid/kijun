// expect: exit 3
// [dcl.fct.def.default]/3, [dcl.constexpr]/1: a default constructor declared constexpr and explicitly defaulted after its first
// declaration is a constexpr constructor, evaluated in constant expressions (S86)
struct S { int x = 3; constexpr S(); };
constexpr S::S() = default;
static_assert(S().x == 3);
constexpr S c;
static_assert(c.x == 3);
int main() { S s; return s.x; }
