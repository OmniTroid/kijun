// expect: exit 0
// [dcl.constexpr]/2, [dcl.fct.def.default]/3: constructors and a destructor declared constexpr and defaulted on their
// first declaration, as the implicitly defined ones constexpr ([class.default.ctor]/4, [class.copy.ctor]/13, [class.dtor]/9):
// the class is literal ([basic.types.general]/9) and its default-initialization a constant expression
struct S { int v = 1; constexpr S() = default; constexpr S(const S&) = default; constexpr ~S() = default; };
constexpr S s;
static_assert(s.v == 1);
constexpr S t = s;
static_assert(t.v == 1);
int main() { return s.v + t.v - 2; }
