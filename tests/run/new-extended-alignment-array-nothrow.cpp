// expect: exit 0
// [expr.new]/20 (S78): array new-expressions of elements with new-extended alignment, the nothrow forms included: operator
// new[](std::size_t, std::align_val_t, const std::nothrow_t&) by the first argument list; [expr.delete]/9: operator
// delete[](void*, std::size_t, std::align_val_t) for elements of a class with a non-trivial destructor
#include <new>
struct alignas(64) S { int v = 3; ~S() {} };
int main() { S* a = new (std::nothrow) S[2]; int r = a[1].v; delete[] a; return r - 3; }
