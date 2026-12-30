// expect: exit 0
// [expr.const.core]/2, [new.delete.array] (S64): with the implementation's <new>, operator new[](std::size_t) selected by
// overload resolution among its declarations
#include <new>
constexpr int f(int n) { int* p = new int[n]{1, 2}; int v = p[0] + p[n - 1]; delete[] p; return v; }
static_assert(f(4) == 1);
static_assert(f(2) == 3);
int main() { return f(5) - 1; }
