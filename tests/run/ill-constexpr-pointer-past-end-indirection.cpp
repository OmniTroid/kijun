// expect: ill-formed
// [expr.unary.op]/1: indirection through a pointer past the end of an array has undefined behavior
constexpr int a[3] = {1, 2, 3};
static_assert(*(a + 3) == 0);
int main() { return 0; }
