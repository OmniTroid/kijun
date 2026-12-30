// expect: exit 0
// [intro.object]/2, /13, /16, [expr.add]/4 (S68): the int a placement new-expression created at the start of storage operator new
// returned for two ints is the first element of an array of two ints implicit object creation created there (the corresponding
// direct subobject of /2), as the subscript needs (MODEL.md 9.1's S68 [D], `implicitAround`)
#include <new>
int main() { void* p = operator new(2 * sizeof(int)); int* q = new (p) int(1); q[1] = 2; int r = q[0] + q[1]; operator delete(p); return r - 3; }
