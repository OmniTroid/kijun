// expect: not in the reference yet
// [basic.life]/2, [intro.object]/2 (S74): after a float in the storage of d.d, d's lifetime has ended; whether its base class subobject
// d.B, whose storage was not reused, is within its lifetime is S69's undecided question (docs/UNCLEAR.md), so reading d.b stops
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d; d.b = 1; d.d = 2; new (&d.d) float(1.5f); int r = d.b; new (&d) D; return r - 1; }
