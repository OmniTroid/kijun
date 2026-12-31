// expect: exit 0
// [basic.life]/2, [class.mi]/6 (S74): a float in the storage of a member of a class with a virtual base class: the walk reaches the
// virtual base class subobject once, in the most derived object, at its canonical path and offset; d and d.d end, d.V (not overlapped)
// is left partly reused; a D created at &d transparently replaces d
#include <new>
struct V { int v; };
struct D : virtual V { int d; };
int main() { D d; d.v = 1; d.d = 2; float* f = new (&d.d) float(1.5f); int r = *f > 1 ? 0 : 1; new (&d) D; return r; }
