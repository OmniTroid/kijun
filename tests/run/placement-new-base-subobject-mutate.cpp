// expect: exit 0
// [basic.life]/7's example without its undefined calls (S74): `new (this) D2` in a member function of the base class B of the D1 a
// placement new-expression created in storage an allocation function returned: this points to a base class subobject, so the D2 is
// a complete object in a region of that storage, ending the D1; the pointer the new-expression gives is used
#include <new>
struct B { virtual int f() { return 0; } B* mutate(); virtual ~B() {} };
struct D1 : B { int f() override { return 1; } };
struct D2 : B { int f() override { return 2; } };
B* B::mutate() { return new (this) D2; }
int main() {
  void* p = operator new(sizeof(D1) + sizeof(D2));
  B* pb = new (p) D1;
  B* q = pb->mutate();
  int r = q->f();
  q->~B();
  operator delete(p);
  return r - 2;
}
