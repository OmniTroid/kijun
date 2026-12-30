// expect: undefined
// [basic.align]/1 (S69): "Attempting to create an object in storage that does not meet the alignment requirements of the
// object's type is undefined behavior": a short at offset 9 of an object whose address is a multiple of 4 is at an odd address
// whatever that address
#include <new>
struct W { int a; int b; unsigned char c[4]; };
int main() { W w{}; short* s = new (w.c + 1) short(1); return *s; }
