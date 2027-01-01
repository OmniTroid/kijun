// expect: exit 7
// [dcl.init.aggr]/6, [dcl.init.list]/3.5, [dcl.init.general]/5, /8 (S83): an element of an aggregate without an initializer is
// copy-initialized from {}; of a class that is not an aggregate with a default constructor that is not user-provided it is
// value-initialized, its padding bits zero, while the aggregate's own padding is left (S81's [I])
#include <new>
struct P { char a; int b; P() = default; P(int) {} };
struct A { int k; P p; };
int main() {
  A x{1};
  unsigned char* q = static_cast<unsigned char*>(operator new(1, &x.p.a + 1));
  int r = *q + 7;
  new (&x) A{1};
  return r;
}
