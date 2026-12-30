// expect: undefined
// [new.delete.single]/10 (S67): the delete-expression's operator delete for a block of memory operator new[] allocated
#include <new>
struct S { int v; S(int x) : v(x) {} ~S() {} };
int main() { void* p = operator new[](sizeof(S)); S* q = new (p) S(1); delete q; return 0; }
