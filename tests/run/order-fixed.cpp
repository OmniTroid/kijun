// expect: exit 0
// The orders the draft fixes do not depend on the policy: the program prints the same under
// --order ltr and --order rtl. Each line names its rule.
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
int a[3];
int& at(int c) { putchar(c); return a[1]; }
struct S { int x, y; };
struct C {
  int v;
  C(int x, int y) : v(x + y) {}
  C& self(int c) { putchar(c); return *this; }
  int m(int x, int y) { return v + x + y; }
};
C& obj(C& c) { putchar('o'); return c; }
struct T {
  int u, w;
  T() : u(p('u')), w(p('w')) {}         // [class.base.init]/15: in declaration order
};
int S::*mp(int c) { putchar(c); return &S::y; }
S& sref(S& s, int c) { putchar(c); return s; }
int main() {
  int r = 0;
  r += p('a') && p('b'); putchar('\n');              // [expr.log.and]/2
  r += !p('a') || p('b'); putchar('\n');             // [expr.log.or]/2
  r += (p('a'), p('b')); putchar('\n');              // [expr.comma]/1
  r += p('a') ? p('b') : p('c'); putchar('\n');      // [expr.cond]/1
  r += p('a') << (p('b') - 'b'); putchar('\n');      // [expr.shift]/4
  int i = 1;
  r += (p('a'), a)[(p('b'), i)]; putchar('\n');      // [expr.sub]/1
  at('b') = p('a'); putchar('\n');                   // [expr.assign]/1: right before left
  at('b') += p('a'); putchar('\n');                  // [expr.assign]/1
  S s = {p('a'), p('b')}; putchar('\n');             // [dcl.init.aggr]/8, [dcl.init.list]/4
  C c{p('a'), p('b')}; putchar('\n');                // [dcl.init.list]/4
  r += obj(c).m(0, 0); putchar('\n');                // [expr.call]/8: the object expression first
  r += obj(c).self(p('a')).v; putchar('\n');         // [expr.call]/8
  C d{1, 2};
  obj(c) = d.self('a'); putchar('\n');               // [over.match.oper]/2: as for the built-in =
  r += sref(s, 'a').*mp('b'); putchar('\n');         // [expr.mptr.oper]/4
  T t; putchar('\n');
  return r > 0 ? 0 : 1;
}
