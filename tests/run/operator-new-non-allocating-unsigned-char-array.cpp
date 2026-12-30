// expect: exit 0
// [intro.object]/3, /13, /14, /16, [basic.indet]/1 (S70): the region is within an array of unsigned char of automatic storage duration
// that can provide storage for an int, whose bytes have erroneous values; the int access through the call's result needs an object of
// type int there, which implicit object creation creates (the maximal array of int within the region and the array, nested within
// it), its value erroneous like the bytes until the write; the overlapped elements of the array end their lifetimes, the array keeps
// its own ([basic.life]/2, [intro.object]/4)
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() { W w; int* p = static_cast<int*>(operator new(sizeof(int), w.c)); *p = 3; return *p == 3 ? 0 : 1; }
