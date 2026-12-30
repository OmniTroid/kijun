// expect: exit 0
// [expr.delete]/2, [intro.object]/2 (S71): the int a placement new-expression created first at the start of storage for one int,
// made the first element of an array by arithmetic from it (implicitAround), deleted through the pointer to it
#include <new>
int main() { void* p = operator new(sizeof(int)); int* q = new (p) int(2); int* e = q + 1; int r = (e - q) + *q; delete q; return r - 3; }
