// expect: exit 0
// [expr.dynamic.cast]/9: dynamic_cast between polymorphic classes of different namespaces
namespace A { struct B { virtual ~B() { } }; }
namespace C { struct D : A::B { int v = 7; }; struct X : A::B { }; }
int main() {
  C::D d;
  A::B* b = &d;
  C::D* p = dynamic_cast<C::D*>(b);
  if (!p || p->v != 7) return 1;
  if (dynamic_cast<C::X*>(b)) return 2;
  return 0;
}
