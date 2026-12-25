// expect: exit 63
// A user-provided copy constructor copies lvalues; a prvalue of the class initializes the
// object itself, without a copy ([dcl.init.general]/16.6.1, [stmt.return]/2, [expr.call]/7);
// the implicit copy constructor of a class with such a member calls it ([class.copy.ctor]/15)
extern "C" int putchar(int);
struct C {
  int n;
  C(int v) : n(v) {}
  C(const C& o) : n(o.n + 10) { putchar('c'); }
};
struct Holder { C c; int k; C arr[2]; };
struct Def { C c; Def(int v) : c(v) {} Def(const Def&) = default; };
C make(int v) { return C(v); }
int take(C x) { return x.n; }
int main() {
  int r = 0;
  C a = 1;
  C b = a;                  // c
  C e(a);                   // c
  C f{a};                   // c
  if (b.n == 11 && e.n == 11 && f.n == 11) r += 1;
  C g = C(2);               // no copy
  C h = make(3);            // no copy
  if (g.n == 2 && h.n == 3) r += 2;
  if (take(a) == 11 && take(C(5)) == 5 && take(6) == 6) r += 4;   // c
  putchar('\n');
  Holder x = {C(1), 2, {C(3), C(4)}};
  Holder y = x;             // ccc
  if (y.c.n == 11 && y.k == 2 && y.arr[1].n == 14) r += 8;
  Def p(7);
  Def q = p;                // c
  if (q.c.n == 17) r += 16;
  putchar('\n');
  const C k = 9;
  C m = k;                  // c: the copy constructor takes a reference to const
  if (m.n == 19) r += 32;
  putchar('\n');
  return r;
}
