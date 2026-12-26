// expect: exit 0
// [namespace.udecl]/3: a using-declarator in D names the static data member B::s: D::s and s in a
// member function of D denote that variable
struct B { static int s; };
int B::s = 3;
struct D : B {
  using B::s;
  int get() { return s; }
};
int main() {
  if (D::s != 3) return 1;
  D::s = 4;
  D d;
  if (d.get() != 4 || B::s != 4) return 2;
  if (&D::s != &B::s) return 3;
  return 0;
}
