// expect: exit 0
// [intro.object]/13, /14, /16, [new.delete.placement]/2 (S76): the pointer argument points to the base class subobject d.B; the
// region is the size argument's bytes there, and the access and the member function call through the result are defined with the
// empty set (the base class subobject itself), so implicit object creation creates nothing and ends no lifetime
#include <new>
struct B { int v; int get() const { return v; } };
struct D : B { int w; };
int main() {
  D d{{1}, 2};
  B* b = static_cast<B*>(operator new(sizeof(B), static_cast<B*>(&d)));
  b->v = 3;
  return b->v == 3 && b->get() == 3 && d.v == 3 && d.w == 2 && b == &d ? 0 : 1;
}
