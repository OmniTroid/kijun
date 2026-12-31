// expect: undefined
// [intro.object]/13, [basic.life]/2, /8 (S76): a float written through the result of the call on the base class subobject d.B needs a
// float created in its storage, which ends the lifetimes of d.v, d.B and d; reading d.v afterwards accesses an object outside its
// lifetime under every set of implicitly created objects that gives the write defined behavior
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() {
  D d{{1}, 2};
  float* f = static_cast<float*>(operator new(sizeof(float), static_cast<B*>(&d)));
  *f = 1.5f;
  int r = d.v;
  new (&d) D{{1}, 2};
  return r;
}
