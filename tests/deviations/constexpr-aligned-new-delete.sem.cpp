// expect: ill-formed
// [expr.delete]/9, [new.delete.single]/11, [expr.const.core]/2 (S65): the delete-expression's operator delete(void*,
// std::size_t) for storage operator new(std::size_t, std::align_val_t) returned violates its precondition: undefined, so no
// core constant expression
#include <new>
constexpr int f() { int* p = new (std::align_val_t(16)) int(4); int v = *p; delete p; return v; }
static_assert(f() == 4);
int main() { return 0; }
