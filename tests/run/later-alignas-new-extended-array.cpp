// expect: not in the reference yet: line 5: a new-expression of a type with new-extended alignment, whose allocation function has an alignment parameter ([basic.align]/3, [expr.new]/20), is not in the reference yet
// [expr.new]/20 (S77): array new-expressions of elements with new-extended alignment too, the nothrow forms included
#include <new>
struct alignas(64) S { int v = 3; ~S() {} };
int main() { S* a = new (std::nothrow) S[2]; int r = a[1].v; delete[] a; return r - 3; }
