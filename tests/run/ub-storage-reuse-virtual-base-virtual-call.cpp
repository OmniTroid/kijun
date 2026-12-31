// expect: undefined
// [basic.life]/2, /7 (S74): a float in the storage of the shared virtual base class subobject ends it; a virtual call through the old
// pointer to it is a member function call for an object whose lifetime has ended
#include <new>
struct V { virtual int f() const { return 1; } int v = 0; };
struct L : virtual V { int l = 0; };
struct R : virtual V { int r = 0; };
struct D : L, R { int f() const override { return 2; } };
int main() { D d; V* pv = &d; new (pv) float(1.5f); int r = pv->f(); new (&d) D; return r; }
