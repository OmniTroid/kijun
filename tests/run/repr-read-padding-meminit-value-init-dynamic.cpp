// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8, [basic.indet]/1 (S83): as repr-read-padding-meminit-value-init.cpp, in storage a
// new-expression obtained, whose padding bits are indeterminate until the mem-initializer `s()` zero-initializes them
#include <new>
struct S { char a; int b; };
struct T { S s; T() : s() {} };
int main() {
  T* t = new T;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t->s.a + 1));
  int r = *p + 7;
  new (t) T;
  delete t;
  return r;
}
