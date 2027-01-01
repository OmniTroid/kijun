// expect: ill-formed: line 5: the constexpr variable 'g' does not have a literal type ([dcl.constexpr]/6, [basic.types.general]/9)
// [basic.types.general]/9, [dcl.constexpr]/6 (MODEL.md 9.2's S86 [I]): a class whose destructor is explicitly defaulted after its first declaration without constexpr is not a literal type, so a constexpr variable of it is ill-formed (S86)
struct S { int x = 8; ~S(); };
S::~S() = default;
constexpr S g;
int main() { return 0; }
