// expect: exit 0
// [intro.object]/2, /7, [class.mi]/6 (S74; before, not in the reference yet): a V created in the storage of the virtual base class
// subobject, at its offset in the most derived object: a complete object in a region of d's storage, ending d.V and d (d.d, not
// overlapped, is left partly reused); a D created at &d replaces d
#include <new>
struct V { int v; };
struct D : virtual V { int d; };
int main() { D d; d.v = 1; d.d = 2; V* p = new (static_cast<V*>(&d)) V{3}; int r = p->v; new (&d) D; return r - 3; }
