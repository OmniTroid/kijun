// expect: ill-formed
// [expr.const.core]/2 (S61): "a function call whose postfix-expression names a pseudo-destructor ... for an object whose
// lifetime did not begin within the evaluation of E"
using I = int;
int g = 1;
constexpr int f() { g.~I(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
