// expect: exit 0
// [namespace.udecl]/12, [over.match.funcs.general]/4: the functions named by a using-declaration in D
// are candidates with an implicit object parameter of type reference to cv D: the cv- and
// ref-qualified overloads of B are chosen as for D's own, and this is converted to the B subobject
struct A0 { int pad = 0; };
struct B {
  int v = 10;
  int f() & { return v + 1; }
  int f() const & { return v + 2; }
  int f() && { return v + 3; }
};
struct D : A0, B {
  using B::f;
};
int main() {
  D d;
  const D& c = d;
  if (d.f() != 11) return 1;
  if (c.f() != 12) return 2;
  if (D().f() != 13) return 3;
  return 0;
}
