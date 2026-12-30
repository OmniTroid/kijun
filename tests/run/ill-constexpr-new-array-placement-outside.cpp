// expect: ill-formed
// [expr.const.core]/2 (S66): an array placement new-expression is not a core constant expression unless its placement argument
// points to storage whose duration began within the evaluation; g's did not
#include <new>
int g[2];
constexpr int f() { int* p = new (g) int[2]{3, 4}; return p[1]; }
static_assert(f() == 4);
int main() { return 0; }
