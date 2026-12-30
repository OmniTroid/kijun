// expect: undefined
// [basic.life]/7, /8, /10, [intro.object]/9 (S68): the pointer to an S whose lifetime an explicit destructor call ended, used after a
// placement new-expression created a T, a type unrelated to S, in its storage: S is not transparently replaced by T, and no object of
// type S can be within its lifetime at that address beside the T (neither type is a subobject's of the other), whatever objects
// implicit object creation created
#include <new>
struct S { int v; ~S() {} };
struct T { int w; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; q->~S(); new (p) T{2}; int r = q->v; operator delete(p); return r - 1; }
