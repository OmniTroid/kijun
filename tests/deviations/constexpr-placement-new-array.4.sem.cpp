// expect: exit 4
// [expr.const.core]/2, [expr.delete]/2 (S66, docs/UNCLEAR.md): the array delete expression of the array placement
// new-expression's result, the same pointer value as the array new-expression's, which designates the new array
// ([basic.life]/10), deallocates the storage the evaluation allocated
#include <new>
constexpr int f() { int* q = new int[2]{1, 2}; int* p = new (q) int[2]{3, 4}; int v = p[1]; delete[] p; return v; }
static_assert(f() == 4);
int main() { return f(); }
