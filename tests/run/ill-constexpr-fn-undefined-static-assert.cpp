// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: an invocation of an undefined constexpr function, defined after the point (MODEL.md 9.2 [I])
constexpr int f();
static_assert(f() == 1);
constexpr int f() { return 1; }
int main() { return 0; }
