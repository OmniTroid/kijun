// expect: exit 7
// [class.base.init]/7, [dcl.init.list]/3.5, [dcl.init.general]/5, /8 (S83): `p{}` for a class that is not an aggregate (it has
// user-declared constructors) whose default constructor is not user-provided: value-initialization, zero-initialized first
#include <new>
struct P { char a; int b; P() = default; P(int) {} };
struct T { P p; T() : p{} {} };
int main() {
  T t;
  unsigned char* q = static_cast<unsigned char*>(operator new(1, &t.p.a + 1));
  int r = *q + 7;
  new (&t) T;
  return r;
}
