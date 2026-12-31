// expect: exit 0
// [basic.compound]/5, [expr.static.cast]/12, [intro.object]/16 (S76): D is a standard-layout class, so d and its base class
// subobject are pointer-interconvertible; the result of the call on the base class subobject converted to D* points to d, and the
// member access through it is defined with the empty set
#include <new>
struct B { int v; };
struct D : B { };
int main() {
  D d;
  d.v = 6;
  void* r = operator new(sizeof(B), static_cast<B*>(&d));
  D* dp = static_cast<D*>(r);
  return dp->v == 6 && dp == &d ? 0 : 1;
}
