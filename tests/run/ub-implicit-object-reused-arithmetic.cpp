// expect: undefined
// [expr.add]/4, [basic.life]/2, [intro.object]/2 (S73; since S68 a bug: the int was made an implicitly created array's first
// element): the int a placement new-expression created after the lifetime of the float created first there ended is a complete
// object, no element of an array implicit object creation created (the float's creation ended those, [basic.life]/2); q + 1 points
// past its end, and the indirection through it is undefined ([expr.unary.op]/1)
#include <new>
using F = float;
int main() { void* p = operator new(8); float* f = new (p) float(1.0f); f->~F(); int* q = new (p) int(1); int* r = q + 1; *r = 2; operator delete(p); return 0; }
