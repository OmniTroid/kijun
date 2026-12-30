// expect: exit 0
// [expr.add]/4, /5 (S71): in storage for one S, the object a placement new-expression created there is the only element of the
// array chosen at the arithmetic, so q + 1 is past its end
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; S* e = q + 1; int r = (e - q) + (e > q); operator delete(p); return r - 2; }
