// expect: ill-formed
// [expr.const.core]/2 (S67): an evaluation that calls operator new is not a constant expression, whatever its placement
// new-expression does
#include <new>
constexpr int f() { void* p = operator new(sizeof(int)); int* q = new (p) int(3); int r = *q; operator delete(p); return r; }
static_assert(f() == 3);
int main() { return 0; }
