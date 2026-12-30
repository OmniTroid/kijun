// expect: not in the reference yet
// [intro.object]/13, /16 (S70): a float written through the result of the call on the storage of p.b: a float created there would end
// p's and p.b's lifetimes; the region is not within an array of unsigned char, the case the machine creates objects in
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; float* f = static_cast<float*>(operator new(sizeof(float), &p.b)); *f = 2.0f; return *f == 2.0f ? 0 : 1; }
