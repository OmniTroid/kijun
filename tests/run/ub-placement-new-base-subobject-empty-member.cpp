// expect: undefined
// [basic.life]/2, /8, [intro.object]/8 (S74): the complete E created in the storage of the empty base class subobject has size 1 and
// overlaps d.v at offset 0, so d.v's lifetime ends; reading it is undefined
#include <new>
struct E { int f() const { return 4; } };
struct D : E { int v; };
int main() { D d; d.v = 1; new (static_cast<E*>(&d)) E; int r = d.v; new (&d) D; return r - 1; }
