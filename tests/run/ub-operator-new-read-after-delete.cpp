// expect: undefined
// [basic.compound]/6, [basic.stc.dynamic.deallocation]/5 (S67): operator delete ends the storage's duration and the lifetime of
// the object a placement new-expression created there; an indirection through a pointer into it is undefined
#include <new>
int main() { void* p = operator new(sizeof(int)); int* q = new (p) int(5); operator delete(p); return *q; }
