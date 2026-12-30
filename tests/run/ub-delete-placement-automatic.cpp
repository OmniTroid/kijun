// expect: undefined
// [expr.delete]/2, [new.delete.single]/10 (S63): the operand points to an object a placement new-expression created in
// storage with automatic storage duration (docs/UNCLEAR.md)
#include <new>
int main() { int x; int* p = new (&x) int(3); delete p; return 0; }
