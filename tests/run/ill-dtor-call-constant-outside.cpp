// expect: ill-formed
// [expr.const.core]/2 (S61): "an invocation of a destructor ... for an object whose lifetime did not begin within the evaluation
// of E"
struct S { int v = 1; };
S g;
constexpr int f() { g.~S(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
