// expect: undefined
// [expr.delete]/10, [new.delete.single]/11 (S67, docs/UNCLEAR.md): the delete-expression of a placement new-expression's result
// in storage operator new returned for more than the object's size passes the size of the deleted object
#include <new>
struct S { int v; S(int x) : v(x) {} ~S() {} };
int main() { void* p = operator new(100); S* q = new (p) S(1); delete q; return 0; }
