// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): `m()` value-initializes an aggregate whose member U has a user-provided
// default constructor: the aggregate's implicit default constructor is not user-provided, so it is zero-initialized as a whole
// first, its padding bits zero (unlike `m{}`, aggregate initialization, eb-repr-read-padding-meminit-aggregate-user-member.cpp)
#include <new>
struct U { int x; U() {} };
struct A { U u; char a; int b; };
struct T { A m; T() : m() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.m.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
