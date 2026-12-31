// expect: exit 0
// [basic.life]/2, [class.mi]/6 (S74): a float in the storage of a virtual base class subobject shared by two base class subobjects: it
// ends that subobject and d, not L or R, whose non-virtual parts it does not overlap; a D created at &d transparently replaces d, so a
// virtual call through a pointer to d.L formed before reaches the new object
#include <new>
struct V { virtual int f() const { return 1; } int v = 0; };
struct L : virtual V { int l = 0; };
struct R : virtual V { int r = 0; };
struct D : L, R { int f() const override { return 2; } };
int main() {
  D d;
  V* pv = &d;
  L* pl = &d;
  float* g = new (pv) float(1.5f);
  int r = *g > 1 ? 0 : 1;
  new (&d) D;
  return r + (pl->f() == 2 ? 0 : 4);
}
