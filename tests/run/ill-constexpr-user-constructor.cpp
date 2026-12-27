// expect: ill-formed
// [expr.const.core]/2: a literal class whose user-provided constructor, not constexpr, initializes the variable
struct S { int a; S() = default; S(int x) : a(x) {} };
constexpr S s(1);
int main() { return s.a; }
