// expect: exit 0
// [conv.array]/1, [intro.object]/3, /13, /14, /16 (S74; before, not in the reference yet): an array-to-pointer conversion of a glvalue
// of type int[2] designating the start of a non-allocating call's region in an array of unsigned char providing storage: the empty
// set gives no object of a type similar to int[2] (the argument points to an unsigned char), so implicit object creation's choice for
// int[2], the maximal array of it in the region, nested within the array; the result the first element of its first element
#include <new>
using A = int[2];
struct W { int pad; unsigned char c[8]; };
int main() { W w; A* pa = static_cast<A*>(operator new(sizeof(A), w.c)); int* e = *pa; e[0] = 1; e[1] = 2; return e[0] + e[1] - 3; }
