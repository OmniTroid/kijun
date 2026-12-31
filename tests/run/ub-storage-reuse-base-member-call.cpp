// expect: undefined
// [basic.life]/2, /7 (S74): a float in the storage of the base class subobject's member ends d.B.b, d.B and d; a member function
// called for d is called for an object whose lifetime has ended
#include <new>
struct B { int b; };
struct D : B { int d; int sum() const { return b + d; } };
int main() { D d; d.b = 1; d.d = 2; new (&d.b) float(1.5f); int r = d.sum(); new (&d) D; return r; }
