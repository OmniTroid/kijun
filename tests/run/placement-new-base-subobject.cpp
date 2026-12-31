// expect: exit 0
// [intro.object]/2, /7, [basic.life]/2, /9 (S74; before, not in the reference yet): a base class subobject is potentially-overlapping,
// so the B created in its storage is no subobject of d and does not transparently replace d.B: a complete object in a region of d's
// storage, read through the new-expression's result; it ends d, d.B and d.v; a D created at &d transparently replaces d
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d; d.v = 1; d.w = 2; B* p = new (static_cast<B*>(&d)) B{3}; int r = p->v; new (&d) D; return r - 3; }
