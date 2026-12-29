// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.defns]/3, [expr.const.core]/2: the destructor of a constexpr variable modifies an
// object whose lifetime did not begin within the hypothetical expression destroying it: no constant destruction
int g = 0;
struct S { int v; constexpr ~S() { g = v; } };
constexpr S s{1};
int main() { return 0; }
