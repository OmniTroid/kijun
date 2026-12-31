// expect: exit 0
// [intro.object]/2, /7, /8, [basic.life]/2 (S74): an E created in the storage of an empty base class subobject: a complete object of
// size 1 at d's address, which overlaps d.v (the base class subobject has zero size, Itanium's empty base at offset 0), ending d.v
// and d; the base class subobject occupies no byte, so no reuse ends its lifetime (MODEL.md 9.1's S74 [I]); a D created at &d
// replaces d
#include <new>
struct E { int f() const { return 4; } };
struct D : E { int v; };
int main() { D d; d.v = 1; E* p = new (static_cast<E*>(&d)) E; int r = p->f(); new (&d) D; return r - 4; }
