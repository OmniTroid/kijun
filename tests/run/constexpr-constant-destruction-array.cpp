// expect: exit 6
// [dcl.constexpr]/6, [expr.const.defns]/3, [class.dtor]/13: constant destruction of a constexpr array of a class with a
// user-provided constexpr destructor, its elements destroyed in the reverse order within the hypothetical expression
struct S { int v; constexpr ~S() { v = -1; } };
constexpr S a[3] = {{1}, {2}, {3}};
static_assert(a[0].v + a[1].v + a[2].v == 6);
int main() { return a[0].v + a[1].v + a[2].v; }
