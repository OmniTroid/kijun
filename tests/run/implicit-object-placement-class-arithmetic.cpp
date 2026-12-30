// expect: exit 0
// [intro.object]/2, /13, /16 (S71; before, a stop): the object of class type a placement new-expression created at the start of
// storage operator new returned for two of them is the first element of the array implicit object creation created there,
// chosen at the arithmetic from it (classAround, MODEL.md 9.1's S71 [D])
#include <new>
struct S { int v; };
int main() { void* p = operator new(2 * sizeof(S)); S* q = new (p) S{1}; q[1].v = 2; int r = q[0].v + q[1].v; operator delete(p); return r - 3; }
