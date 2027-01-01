// expect: undefined
// [class.prop]/8: an aggregate whose destructor is explicitly defaulted after its first declaration has a user-provided
// destructor ([dcl.fct.def.default]/5) and no trivial destructor, so it is not an implicit-lifetime class; implicit object
// creation in the storage an allocation function returned creates no object of it ([intro.object]/13), and the member access
// through it is undefined ([basic.life]/8, [ub:intro.object.implicit.create]) (S86)
#include <new>
struct S { int x; ~S(); };
S::~S() = default;
int main() {
  void* p = operator new(sizeof(S));
  S* q = static_cast<S*>(p);
  q->x = 1;
  int r = q->x;
  operator delete(p);
  return r;
}
