// expect: exit 0
// [class.temporary]/6, [expr.call]/7: a constructor's by-value parameter, by parentheses, by braces and by a
// mem-initializer: the temporary its reference member binds persists for the parameter's lifetime, to the end of the
// full-expression (the variable's initialization, the mem-initializer). [class.base.init]/8 does not apply: the
// reference member bound is the parameter's, not one of the class being initialized
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct C { int x; C(T0 t) : x(t.m.v) { putchar('k'); } ~C() { putchar('c'); } };
struct D { C c; D() : c(T0{M{4}}) { putchar('d'); } };
int main() {
  { C c(T0{M{3}}); putchar('b'); }
  putchar('|');
  { C c{T0{M{5}}}; putchar('b'); }
  putchar('|');
  { D d; putchar('b'); if (d.c.x != 4) return 1; }
  putchar('\n');
  return 0;
}
