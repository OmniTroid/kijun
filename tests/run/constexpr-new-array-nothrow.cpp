// expect: exit 0
// [expr.const.core]/2 (S65): operator new[](std::size_t, const std::nothrow_t&) ([new.delete.array]/5), replaceable, in a
// constant evaluation, its storage deallocated by delete[]
#include <new>
constexpr int f() { int* p = new (std::nothrow) int[3]{1, 2, 3}; int v = p[2]; delete[] p; return v; }
static_assert(f() == 3);
int main() { return 0; }
