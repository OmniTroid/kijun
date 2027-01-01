// expect: exit 8
// [dcl.fct.def.default]/3, [dcl.constexpr]/1: a constexpr destructor explicitly defaulted after its first declaration, so the
// class is a literal type ([basic.types.general]/9); its objects are destroyed in constant evaluations, and a constexpr
// variable of it has constant destruction ([dcl.constexpr]/6) (S86)
struct S { int x = 8; constexpr ~S(); };
constexpr S::~S() = default;
constexpr int f() { S s; return s.x; }
static_assert(f() == 8);
constexpr S g;
int main() { return f(); }
