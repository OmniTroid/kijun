// expect: not in the reference yet
// [intro.object]/13, /16 (S70): the int created in the array of unsigned char of static storage duration would have the value of the
// bytes, which zero-initialization gave (its object representation)
#include <new>
struct W { int pad; unsigned char c[4]; };
W w;
int main() { int* p = static_cast<int*>(operator new(sizeof(int), w.c)); return *p; }
