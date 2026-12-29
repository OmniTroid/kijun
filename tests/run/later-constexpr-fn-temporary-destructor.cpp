// expect: not in the reference yet
// [class.temporary]/4, [expr.const.core]/2: the destruction of a temporary invokes a user-provided constexpr destructor; S52: the constant mode stops at the class temporary (slice 3)
struct S { int v; constexpr ~S() {} };
static_assert(S{1}.v == 1);
int main() { return 0; }
