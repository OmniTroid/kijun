// expect: ill-formed
// [expr.const.core]/2, [expr.unary.op]/1: an indirection through a past-the-end pointer a constexpr function returns
constexpr int a[2] = {1, 2};
constexpr const int* end() { return a + 2; }
static_assert(*end() == 0);
int main() { return 0; }
