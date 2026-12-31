// expect: exit 0
// [conv.array]/1, [intro.object]/14 (S74): the int access made implicit object creation's choice (an array of two ints in the region);
// a later conversion of a glvalue of type int[2] at the region's start reads that array, as at the start of an allocation function
// call's storage (S73's case (b))
#include <new>
using A = int[2];
struct W { int pad; unsigned char c[8]; };
int main() { W w; void* v = operator new(sizeof(A), w.c); *static_cast<int*>(v) = 4; int* e = *static_cast<A*>(v); e[1] = 5; return e[0] + e[1] - 9; }
