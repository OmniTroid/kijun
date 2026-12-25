// expect: exit 7
// [class.member.lookup]: the candidates are the overloads of the class that declares the name; the
// object of a derived class binds their implicit object parameters by a derived-to-base Conversion
// ([over.match.funcs.general]/4, [over.ics.ref]/1), the same for each, so the qualification decides
// (/3.2.6) and the arguments.
struct B {
  int f() { return 1; }
  int f() const { return 2; }
  int g(int) { return 10; }
};
struct D : B { int g(double) { return 5; } };
int main() {
  D d;
  const D& cd = d;
  return d.f() + cd.f() * 0 + d.g(1) + 1 + (cd.f() - 2);
}
