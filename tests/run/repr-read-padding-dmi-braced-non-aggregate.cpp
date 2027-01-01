// expect: exit 7
// [class.mem.general], [dcl.init.list]/3.5, [dcl.init.general]/5, /8 (S83): a default member initializer `P p{};` of a class that
// is not an aggregate value-initializes the member, its padding bits zero
#include <new>
struct P { char a; int b; P() = default; P(int) {} };
struct T { P p{}; T() {} };
int main() {
  T t;
  unsigned char* q = static_cast<unsigned char*>(operator new(1, &t.p.a + 1));
  int r = *q + 7;
  new (&t) T;
  return r;
}
