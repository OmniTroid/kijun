// expect: exit 0
// [basic.lookup.argdep]/3: a complete class's associated entities include its direct and indirect
// base classes, whose namespaces are associated namespaces (/4)
namespace A { struct B { }; int f(const B&) { return 1; } }
namespace C { struct M : A::B { }; }
namespace D { struct X : C::M { }; int g(X*) { return 2; } }
int main() {
  D::X x;
  if (f(x) != 1) return 1;
  if (g(&x) != 2) return 2;
  return 0;
}
