// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/9, [basic.indet]/1 (S83): a member no mem-initializer names, without a default member initializer, is
// default-initialized, no zero-initialization: its padding bits keep the erroneous values of automatic storage
#include <new>
struct S { char a; int b; };
struct T { S s; T() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.s.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
