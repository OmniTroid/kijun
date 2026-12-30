// expect: exit 1
// [expr.new]/8.2.1, [expr.const.core]/2 (S66): within a constant evaluation, the non-allocating form with an invalid bound gives
// the null pointer value, which is no exception, and the null placement argument is never passed to an allocation function
#include <new>
constexpr int f(int n) { int buf[2] = {1, 2}; int* p = new (buf) int[n]; return p == nullptr; }
static_assert(f(-1) == 1);
int main() { return f(-1); }
