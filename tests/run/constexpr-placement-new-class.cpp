// expect: exit 10
// [expr.const.core]/2: a placement new-expression re-creating a local aggregate, its result and the variable's name both
// designating the new object ([basic.life]/10)
#include <new>
struct S { int v; };
constexpr int f() { S s{1}; S* p = new (&s) S{5}; return p->v + s.v; }
static_assert(f() == 10);
int main() { return f(); }
