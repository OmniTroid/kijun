// expect: not in the reference yet
// [intro.object]/2, /13, /16 (S68): the object of class type a placement new-expression created at the start of storage operator
// new returned for two of them, which implicit object creation may have made the first element of an array: arithmetic from it
// (for a scalar the machine makes that choice, implicit-object-placement-arithmetic.cpp)
#include <new>
struct S { int v; };
int main() { void* p = operator new(2 * sizeof(S)); S* q = new (p) S{1}; q[1].v = 2; int r = q[0].v + q[1].v; operator delete(p); return r - 3; }
