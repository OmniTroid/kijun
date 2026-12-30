// expect: ill-formed
// [expr.const.core]/2 (S66): the array placement new-expression in place of the array an array new-expression of the evaluation
// allocated is a core constant expression, but that storage is not deallocated within the evaluation
#include <new>
constexpr int f() { int* q = new int[2]{1, 2}; int* p = new (q) int[2]{3, 4}; return p[1]; }
static_assert(f() == 4);
int main() { return 0; }
