// expect: undefined
// [intro.object]/13, /16, [basic.life]/2, [class.dtor]/18 (S76; S70 stopped): a float written through the result of the call on the
// storage of p.b needs a float created there, which ends the lifetimes of p.b and of p, whose storage it partly reuses; at block exit
// p's trivial destructor is invoked for an object whose lifetime ended (MODEL.md 9.1's S61 [I]); the run form with a P created at &p
// first is operator-new-non-allocating-subobject-other-type.cpp
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; float* f = static_cast<float*>(operator new(sizeof(float), &p.b)); *f = 2.0f; return *f == 2.0f ? 0 : 1; }
