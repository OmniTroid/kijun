// expect: ill-formed: line 6: the constexpr variable 'b' is not constant-initializable: it invokes a non-constexpr function ([expr.const.core]/2) ([dcl.constexpr]/6)
// [dcl.fct.def.default]/3's note (MODEL.md 9.2's S86 [I]): a copy constructor explicitly defaulted after its first declaration without constexpr is not a constexpr constructor (S86)
struct S { int x; constexpr S() : x(4) {} S(const S&); };
S::S(const S&) = default;
constexpr S a;
constexpr S b(a);
int main() { return b.x; }
