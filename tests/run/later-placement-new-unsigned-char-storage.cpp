// expect: not in the reference yet
// [intro.object]/3, [basic.align]/1 (S69): an array of unsigned char provides storage for an int a placement new-expression
// creates in it, at an address aligned for an int only if the implementation places the array at one: the policy guarantees
// a complete object no more alignment than its type's (DESIGN.md component 1; storage-reuse-unsigned-char-struct.cpp has
// storage the class's alignment guarantees)
#include <new>
int main() { unsigned char buf[4]; int* p = new (buf) int(3); return *p; }
