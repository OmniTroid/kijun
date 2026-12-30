// expect: undefined
// [basic.compound]/6, [basic.life]/7 (S67): an explicit destructor call through a pointer into storage operator delete deallocated
#include <new>
struct S { int v; ~S() {} };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1}; operator delete(p); q->~S(); return 0; }
