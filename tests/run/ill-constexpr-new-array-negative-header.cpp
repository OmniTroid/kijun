// expect: ill-formed
// [expr.new]/8, [expr.const.core]/2 (S64): with <new>, the invalid bound's exception object is constructed and not
// destroyed within the evaluation
#include <new>
constexpr int f(int n) { int* p = new int[n]; delete[] p; return 1; }
static_assert(f(-1) == 1);
int main() { return 0; }
