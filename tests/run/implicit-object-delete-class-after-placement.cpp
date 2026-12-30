// expect: exit 1
// [expr.delete]/2, /5, [intro.object]/13's note (S71): a member written through an S* before any object was there (the choice:
// S[1], its member of class type M, not an implicit-lifetime class, not begun), a placement new-expression of an S at the start,
// then a delete-expression of the old pointer: the destructor of the new object runs (destroying its M) and the storage is
// deallocated
#include <new>
int d = 0;
struct M { ~M() { ++d; } };
struct S { int v; M m; };
int main() { void* p = operator new(sizeof(S)); S* q = static_cast<S*>(p); q->v = 1; new (p) S{2}; delete q; return d; }
