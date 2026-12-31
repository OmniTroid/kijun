// expect: exit 0
// [basic.life]/2, /10 (S74): a float created in the storage of the base class subobject of a polymorphic class, over its record of the
// dynamic type: d and d.B end; a D created at &d transparently replaces d, its constructor writing new records, so a virtual call
// through the old pointer to the base class subobject reaches the new object's ([basic.life]/10, the corresponding direct subobject)
#include <new>
struct B { virtual int f() const { return 1; } int v = 0; };
struct D : B { int f() const override { return 2; } int w = 0; };
int main() {
  D d;
  B* pb = &d;
  float* g = new (pb) float(1.5f);
  int r = *g > 1 ? 0 : 1;
  D* nd = new (&d) D;
  return r + (nd->f() == 2 ? 0 : 4) + (pb->f() == 2 ? 0 : 8);
}
