// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): a mem-initializer `S()` value-initializes the base class subobject, its
// padding bits zero; byte 1 of it read through an unsigned char created over it
#include <new>
struct S { char a; int b; };
struct D : S { int c; D() : S() {} };
int main() {
  D d;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &d.a + 1));
  int r = *p + 7;
  new (&d) D;
  return r;
}
