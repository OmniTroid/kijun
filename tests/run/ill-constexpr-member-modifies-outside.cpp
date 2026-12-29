// expect: ill-formed
// [expr.const.core]/2: "a modification of an object ... unless it is applied to a non-volatile lvalue of literal type that
// refers to a non-volatile object whose lifetime began within the evaluation of E": a member function modifying, through
// `this`, an object whose lifetime did not begin within the evaluation
struct S { int v; constexpr int set() { v = 2; return 1; } };
S s{1};
constexpr int g() { return s.set(); }
static_assert(g() == 1);
int main() { return 0; }
