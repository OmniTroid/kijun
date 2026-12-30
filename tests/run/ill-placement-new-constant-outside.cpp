// expect: ill-formed
// [expr.const.core]/2: a placement new-expression is not a core constant expression unless its argument points to storage
// whose duration began within the evaluation; g's did not
#include <new>
int g = 1;
constexpr int f() { new (&g) int(4); return 1; }
static_assert(f() == 1);
int main() { return 0; }
