// expect: not in the reference yet
// [intro.object]/2: a base class subobject is potentially-overlapping, so a B created in its storage is no subobject of d
// ([basic.life]/9: not transparently replaceable)
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d; d.v = 1; d.w = 2; B* p = new (static_cast<B*>(&d)) B{3}; return p->v; }
