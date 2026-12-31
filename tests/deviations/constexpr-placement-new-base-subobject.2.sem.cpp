// expect: ill-formed
// [intro.object]/2, /7, /8, [basic.life]/9, [expr.const.core]/2.20.2.1 (S74): an empty base class subobject is potentially-overlapping
// too (and of zero size), so the E created in its storage is no subobject of d and the base class subobject is not transparently
// replaceable by it: the placement new-expression is not a core constant expression
#include <new>
struct E { constexpr int f() const { return 4; } };
struct D : E { int v; };
constexpr int g() { D d{}; new (static_cast<E*>(&d)) E; int r = static_cast<E&>(d).f(); new (&d) D{}; return r; }
static_assert(g() == 4);
int main() { return 0; }
