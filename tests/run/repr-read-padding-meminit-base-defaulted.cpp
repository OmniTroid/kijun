// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/8, [dcl.fct.def.default]/5 (S83): the default constructor of S, defaulted on its first
// declaration, is not user-provided, so `S()` zero-initializes the base class subobject first, its padding bits zero
#include <new>
struct S { char a; int b; S() = default; S(int) {} };
struct D : S { int c; D() : S() {} };
int main() {
  D d;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &d.a + 1));
  int r = *p + 7;
  new (&d) D;
  return r;
}
