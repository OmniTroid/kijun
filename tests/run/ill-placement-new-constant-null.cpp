// expect: ill-formed
// [expr.new]/22: the non-allocating form returning null is undefined, which a core constant expression does not evaluate
// ([expr.const.core]/2)
#include <new>
constexpr int f() { int* p = nullptr; new (p) int(4); return 1; }
static_assert(f() == 1);
int main() { return 0; }
