// expect: exit 4
// [expr.const.core]/2, [basic.life]/9 (S66): an array placement new-expression whose allocation function is operator
// new[](std::size_t, void*) and whose placement argument points to the first element of an array object of its allocated type
// that an array new-expression of the evaluation created (transparently replaceable, storage whose duration began within the
// evaluation) is a core constant expression
#include <new>
constexpr int f() { int* q = new int[2]{1, 2}; int* p = new (q) int[2]{3, 4}; int v = p[1]; delete[] q; return v; }
static_assert(f() == 4);
int main() { return f(); }
