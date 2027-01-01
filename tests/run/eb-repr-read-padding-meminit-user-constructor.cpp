// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/7, [dcl.init.general]/8 (S83): `s()` for a class whose default constructor is user-provided is
// default-initialization without zero-initialization: the padding bits stay erroneous
#include <new>
struct S { char a; int b; S() {} };
struct T { S s; T() : s() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.s.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
