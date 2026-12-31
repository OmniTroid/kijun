// expect: exit 0
// [intro.object]/2, [basic.life]/2 (S74): B is not POD for the purpose of layout, so D's member c is in its tail padding (sizeof(D) ==
// sizeof(B), the Itanium layout); a complete B created in the base class subobject's storage occupies sizeof(B) bytes and ends c too;
// a D created at &d replaces d
#include <new>
struct B { int a; short b; B() : a(1), b(2) {} };
struct D : B { short c; D() : c(3) {} };
int main() {
  static_assert(sizeof(D) == sizeof(B));
  D d;
  B* p = new (static_cast<B*>(&d)) B;
  int r = p->a + p->b;
  new (&d) D;
  return r + d.c - 6;
}
