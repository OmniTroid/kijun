// expect: exit 1
// [class.temporary]/4, [expr.const.core]/2: the destruction of a temporary at the end of its full-expression invokes a
// user-provided constexpr destructor (S55; S53 stopped at the temporary's destruction, slice 3)
struct S { int v; constexpr ~S() {} };
static_assert(S{1}.v == 1);
int main() { return S{1}.v; }
