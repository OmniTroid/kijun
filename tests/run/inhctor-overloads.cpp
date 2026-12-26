// expect: exit 0
// [namespace.udecl]/13, [over.match.ctor]: overload resolution among the inherited constructors
extern "C" int putchar(int);
struct B {
  int v;
  B(int) : v(1) { }
  B(char) : v(2) { }
  B(double) : v(3) { }
  B(int, int) : v(4) { }
  B(int, double) : v(5) { }
};
struct D : B { using B::B; };
int main() {
  D a(1), b('c'), c(1.5), d(1, 2), e(1, 2.0);
  return a.v == 1 && b.v == 2 && c.v == 3 && d.v == 4 && e.v == 5 ? 0 : 1;
}
