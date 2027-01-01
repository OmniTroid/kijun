// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): `S()` in the constructor of the most derived object value-initializes its
// virtual base class subobject, zero-initialized first, its padding bits zero
#include <new>
struct S { char a; int b; };
struct D : virtual S { int c; D() : S() {} };
int main() {
  D d;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &d.a + 1));
  int r = *p + 7;
  new (&d) D;
  return r;
}
