// expect: not in the reference yet
// [class.temporary]/4, [expr.const.core]/2: the destruction of a temporary invokes a user-provided constexpr destructor; S53: the constant mode stops at the temporary's destruction (slice 3; S52 stopped at the class temporary)
struct S { int v; constexpr ~S() {} };
static_assert(S{1}.v == 1);
int main() { return 0; }
