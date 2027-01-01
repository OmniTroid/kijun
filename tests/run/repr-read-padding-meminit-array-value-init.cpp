// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): `m()` value-initializes an array member, each element zero-initialized
// first (S's default constructor is not user-provided), their padding bits zero
#include <new>
struct S { char a; int b; };
struct T { S m[2]; T() : m() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.m[1].a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
