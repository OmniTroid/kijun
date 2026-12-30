// expect: ill-formed
// [intro.object]/2, /8, [basic.life]/9, [expr.const.core]/2 (S62): a base class subobject is potentially-overlapping, so a B
// created in its storage is no subobject of d and the base class subobject is not transparently replaceable by it: the
// placement new-expression is not a core constant expression
#include <new>
struct B { int v; };
struct D : B { int w; };
constexpr int f() { D d{{1}, 2}; new (static_cast<B*>(&d)) B{3}; return d.v; }
static_assert(f() == 3);
int main() { return 0; }
