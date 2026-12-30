// expect: exit 0
// [expr.new]/8.2.1, [expr.const.core]/2 (S65): within a constant evaluation, a nothrow form with an invalid bound gives the
// null pointer value, which is no exception: the evaluation is constant
#include <new>
constexpr int f(int n) { int* p = new (std::nothrow) int[n]; return p == nullptr; }
static_assert(f(-1) == 1);
int main() { return 0; }
