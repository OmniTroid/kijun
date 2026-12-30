// expect: exit 0
// [basic.life]/1.5, /9, /10 (S68): after an explicit destructor call ended the lifetime of the S a placement new-expression created
// in storage operator new returned, a placement new-expression of another type creates the first object there anew
// (`reuseAnew`); the pointer to the storage's start designates it, and compares equal to the old pointer (the same address)
#include <new>
struct S { int v; ~S() {} };
struct T { int w; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; q->~S(); T* t = new (p) T{2}; bool same = static_cast<void*>(t) == static_cast<void*>(q); int r = t->w; operator delete(p); return r - 2 + (same ? 0 : 1); }
