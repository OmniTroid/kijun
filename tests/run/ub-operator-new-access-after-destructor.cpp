// expect: undefined
// [basic.life]/8 (S67): an access to the object a placement new-expression created in storage operator new returned, after an
// explicit destructor call ended its lifetime
#include <new>
struct S { int v; ~S() {} };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; q->~S(); int r = q->v; operator delete(p); return r; }
