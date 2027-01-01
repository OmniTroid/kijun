// expect: ill-formed: line 6: the condition of the static_assert-declaration is not a constant expression: it invokes a non-constexpr function ([expr.const.core]/2) ([dcl.pre]/13)
// [dcl.fct.def.default]/3's note against [class.dtor]/9 (MODEL.md 9.2's S86 [I]): a destructor explicitly defaulted after its first declaration without constexpr is not a constexpr destructor, so its invocation is not a core constant expression ([expr.const.core]/2) (S86)
struct S { int x = 8; ~S(); };
S::~S() = default;
constexpr int f() { S s; return s.x; }
static_assert(f() == 8);
int main() { return 0; }
