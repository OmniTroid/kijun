// expect: undefined
// [conv.array]/1, [intro.object]/13, /14 (S74): a glvalue of type int[2] at the start of a region of 4 bytes: the empty set gives no
// object of a type similar to int[2], and no object of that type fits in the region, so no set of implicitly created objects gives the
// conversion defined behavior
#include <new>
using A = int[2];
struct W { int pad; unsigned char c[8]; };
int main() { W w; A* pa = static_cast<A*>(operator new(sizeof(int), w.c)); int* e = *pa; return e == nullptr; }
