// expect: exit 3
// [expr.eq]/4 (S69): the pointer to the int and the pointer to the float created in its storage represent the same address, so
// as void* they compare equal
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); void* a = f; void* b = &i; int r = a == b ? 3 : 4; new (&i) int(0); return r; }
