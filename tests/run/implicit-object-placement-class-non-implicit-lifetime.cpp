// expect: exit 0
// [intro.object]/2, /13 (S71): the object of a class that is not an implicit-lifetime class a placement new-expression created at
// the start of storage for two: arithmetic from it chooses the array of the class, whose second element a placement
// new-expression creates
#include <new>
int d = 0;
struct S { int v; ~S() { d += v; } };
int main() { void* p = operator new(2 * sizeof(S)); S* q = new (p) S{1}; S* q1 = new (q + 1) S{2}; int r = q[0].v + q1->v; q1->~S(); q->~S(); operator delete(p); return r + d - 6; }
