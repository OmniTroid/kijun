// expect: not in the reference yet
// [basic.life]/1, /2 (S67): a placement new-expression of an object of another type where the object a placement new-expression
// created in storage operator new returned ended its lifetime (an object of another type in an object's storage)
#include <new>
struct S { int v; ~S() {} };
struct T { int w; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; q->~S(); T* t = new (p) T{2}; int r = t->w; operator delete(p); return r - 2; }
