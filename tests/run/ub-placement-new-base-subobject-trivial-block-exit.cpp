// expect: undefined
// [intro.object]/2, /7, [basic.life]/2, /9 (S74; before, not in the reference yet: `later-placement-new-base-subobject.cpp`): a base
// class subobject is potentially-overlapping, so the B created in its storage is no subobject of d and transparently replaces nothing:
// a complete object in a region of d's storage, which ends the lifetimes of d, d.B and d.v; reading through the new pointer is
// defined, but at block exit d's trivial destructor is invoked for an object whose lifetime ended ([class.dtor]/18, S61's [I])
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d; d.v = 1; d.w = 2; B* p = new (static_cast<B*>(&d)) B{3}; return p->v; }
