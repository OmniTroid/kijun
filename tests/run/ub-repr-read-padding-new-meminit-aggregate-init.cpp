// expect: undefined
// [class.base.init]/7, [dcl.init.list]/3.4, [basic.indet]/1, /2 (S83): `s{}` aggregate-initializes the member of an object a
// new-expression created, its padding bits indeterminate; the unsigned char created over one has an indeterminate value
#include <new>
struct S { char a; int b; };
struct T { S s; T() : s{} {} };
int main() {
  T* t = new T;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t->s.a + 1));
  return *p + 7;
}
