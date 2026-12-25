// expect: exit 0
// expect rtl: exit 0
// The arguments of a constructor in a parenthesized initialization are those of a call
// ([dcl.init.general]/16.6.2.1, [intro.execution]/14): their order is open ([expr.call]/8). In
// a braced-init-list they are evaluated in order ([dcl.init.list]/4). Lines: "ab" or "ba", then
// "ab", then "ab" or "ba", then "ab", then "ab" or "ba", then "ab".
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
struct C {
  int v;
  C(int x, int y) : v(x - y) {}
};
struct D {
  C a, b;
  D() : a(p('a'), p('b')), b{p('a'), p('b')} {}
};
int main() {
  C x(p('a'), p('b')); putchar('\n');
  C y{p('a'), p('b')}; putchar('\n');
  int r = C(p('a'), p('b')).v; putchar('\n');
  r += C{p('a'), p('b')}.v; putchar('\n');
  D d; putchar('\n');
  return x.v == -1 && y.v == -1 && r == -2 && d.a.v == -1 && d.b.v == -1 ? 0 : 1;
}
