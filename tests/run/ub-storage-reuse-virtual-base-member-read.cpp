// expect: undefined
// [basic.life]/2, /8, [class.mi]/6 (S74): a float in the storage of the virtual base class subobject ends it, so reading its member
// through the old pointer accesses an object whose lifetime has ended
#include <new>
struct V { int v; };
struct D : virtual V { int d; };
int main() { D d; d.v = 1; d.d = 2; V* pv = &d; new (pv) float(1.5f); int r = pv->v; new (&d) D; return r; }
