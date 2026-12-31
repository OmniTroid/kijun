// expect: exit 0
// [basic.life]/2, [intro.object]/2, /4 (S74; before, not in the reference yet): a float created in the storage of the member d.d of a
// class with a base class: the walk of d's storage reaches its base class subobject, whose storage is its class's non-virtual size
// (Itanium nvsize) and does not overlap the float, and ends d.d and d; a D created at &d transparently replaces d ([basic.life]/9)
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d; d.b = 1; d.d = 2; float* f = new (&d.d) float(1.5f); int r = *f > 1 ? 0 : 1; new (&d) D; return r; }
