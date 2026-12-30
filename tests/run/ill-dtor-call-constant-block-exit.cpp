// expect: ill-formed
// [expr.const.core]/2, [class.dtor]/18, [basic.life]/11 (S61): an automatic object of a class with a non-trivial destructor
// destroyed explicitly and then at the end of its block
struct S { int v = 1; constexpr ~S() {} };
constexpr int f() { S s; s.~S(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
