// expect: exit 0
// expect rtl: exit 0
// [expr.call]/8: the postfix-expression, the object expression with it, is sequenced before the
// arguments, whose order is open: "oab" or "oba", in a call of a non-static member function and
// of a static one.
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
struct S {
  int v;
  int m(int x, int y) { return v + x - y; }
  static int s(int x, int y) { return x - y; }
};
S g;
S& obj() { putchar('o'); return g; }
int main() {
  int r = obj().m(p('a'), p('b'));
  putchar('\n');
  r += obj().s(p('a'), p('b'));
  putchar('\n');
  return r == -2 ? 0 : 1;
}
