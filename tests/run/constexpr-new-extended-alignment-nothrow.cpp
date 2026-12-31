// expect: exit 0
// [expr.const.core]/2 (S78): the nothrow aligned forms of new-expressions within a constant evaluation, single and array
#include <new>
struct alignas(32) S { int v = 3; };
constexpr int f() { S* p = new (std::nothrow) S; int r = p->v; delete p; S* q = new (std::nothrow) S[2]; r += q[1].v; delete[] q; return r; }
static_assert(f() == 6);
int main() { return f() - 6; }
