// expect: exit 0
// [intro.object]/13, /16, [basic.life]/2 (S76; S70 stopped): a float written through the result of the call on the storage of p.b
// needs a float created there, which ends the lifetimes of p.b and of p, whose storage it partly reuses; the float is written, then
// read, and a P created at &p transparently replaces p before block exit (ub-operator-new-non-allocating-subobject-other-type-block-exit.cpp
// has no such P)
#include <new>
struct P { int a; int b; };
int main() {
  P p{1, 2};
  float* f = static_cast<float*>(operator new(sizeof(float), &p.b));
  *f = 2.0f;
  bool ok = *f == 2.0f;
  new (&p) P{1, 2};
  return ok ? 0 : 1;
}
