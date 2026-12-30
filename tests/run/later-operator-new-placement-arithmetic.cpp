// expect: not in the reference yet
// [intro.object]/2, /13, /16, [expr.add]/4 (S67): the int a placement new-expression created at the start of storage operator new
// returned for two ints may be the first element of an array of two ints implicit object creation created there
#include <new>
int main() { void* p = operator new(2 * sizeof(int)); int* q = new (p) int(1); q[1] = 2; int r = q[0] + q[1]; operator delete(p); return r - 3; }
