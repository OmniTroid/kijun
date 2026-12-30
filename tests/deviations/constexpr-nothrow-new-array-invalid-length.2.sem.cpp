// expect: exit 0
// [expr.new]/8.2.1, [expr.const.core]/2 (S65): more initializers than elements with a nothrow form, the null pointer value
#include <new>
constexpr int f(int n) { int* p = new (std::nothrow) int[n]{1, 2, 3}; return p == nullptr; }
static_assert(f(2) == 1);
int main() { return 0; }
