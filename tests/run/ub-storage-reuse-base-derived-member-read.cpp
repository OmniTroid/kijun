// expect: undefined
// [basic.life]/2, /8 (S74): after a float in the storage of d.d, d.d's lifetime has ended and the float does not transparently replace
// it ([basic.life]/9: not of its type), so reading d.d is an access to an object outside its lifetime
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d; d.b = 1; d.d = 2; new (&d.d) float(1.5f); int r = d.d; new (&d) D; return r; }
