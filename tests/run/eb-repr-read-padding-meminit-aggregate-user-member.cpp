// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/7, [dcl.init.list]/3.4, [dcl.init.aggr]/6 (S83, S65): `m{}` for an aggregate is aggregate initialization: no
// zero-initialization of the aggregate, its padding bits erroneous (unlike `m()`, repr-read-padding-meminit-aggregate-user-member.cpp)
#include <new>
struct U { int x; U() {} };
struct A { U u; char a; int b; };
struct T { A m; T() : m{} {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.m.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
