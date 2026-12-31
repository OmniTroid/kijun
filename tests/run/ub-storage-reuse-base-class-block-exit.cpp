// expect: undefined
// [basic.life]/2, [intro.object]/2 (S74; before, not in the reference yet: `later-storage-reuse-base-class.cpp`): a float created in
// the storage of d.d ends the lifetimes of d.d and of d, the float nested within neither; the base class subobject d.B, whose storage
// (its class's non-virtual size) the float does not overlap, is left partly reused (MODEL.md 9.1's S69 [I]); at block exit d's
// trivial destructor is invoked for an object whose lifetime ended ([class.dtor]/18, S61's [I], MODEL.md 9.1)
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d; d.b = 1; d.d = 2; float* f = new (&d.d) float(1.5f); return *f > 1 ? 0 : 1; }
