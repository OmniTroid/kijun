// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/7, [dcl.init.list]/3.4, [basic.indet]/1 (S83; MODEL.md 9.1's S81 [I]): `s{}` for an aggregate is aggregate
// initialization, which initializes the members and not the padding, erroneous in automatic storage. Before S83 a stop
#include <new>
struct S { char a; int b; };
struct T { S s; T() : s{} {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.s.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
