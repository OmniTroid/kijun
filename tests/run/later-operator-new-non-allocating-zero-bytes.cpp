// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created in storage whose bytes had values, with no value written since, whose value would come from that storage's object representation ([intro.object]/13, [basic.types.general]/4; build order step 4) or be indeterminate, is not in the reference yet
// [intro.object]/13, /16 (S70; S76: the int is created, the stop is at its read): the int created in the array of unsigned char of
// static storage duration would have the value of the bytes, which zero-initialization gave (its object representation)
#include <new>
struct W { int pad; unsigned char c[4]; };
W w;
int main() { int* p = static_cast<int*>(operator new(sizeof(int), w.c)); return *p; }
