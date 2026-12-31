// expect: not in the reference yet
// [basic.life]/2, [intro.object]/8 (S74, MODEL.md 9.1's S74 [I], docs/UNCLEAR.md): the empty base class subobject has zero size and
// occupies no byte, so the E created in its storage does not reuse its storage, while d's lifetime ends; whether the base class
// subobject is within its lifetime is S69's undecided question for a subobject whose storage was not reused, so the call stops
#include <new>
struct E { int f() const { return 4; } };
struct D : E { int v; };
int main() { D d; d.v = 1; new (static_cast<E*>(&d)) E; int r = static_cast<E&>(d).f(); new (&d) D; return r - 4; }
