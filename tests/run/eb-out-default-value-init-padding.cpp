// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.general]/9.1, [basic.indet]/1 (S83, S86): value-initialization by a default constructor explicitly defaulted after
// its first declaration does not zero-initialize the object, so its padding bits keep the erroneous values of automatic
// storage: the padding byte after `a`, read through unsigned char
#include <new>
struct S { char a; int b; S(); };
S::S() = default;
int main() {
  S s = S();
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &s.a + 1));
  int r = *p + 7;
  new (&s) S;
  return r;
}
