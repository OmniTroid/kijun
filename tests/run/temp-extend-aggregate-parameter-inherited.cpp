// expect: exit 0
// [class.temporary]/6, [class.inhctor.init]/1, [expr.call]/7: an inherited constructor's by-value parameter, whose
// reference member's temporary persists for the parameter's lifetime: to the end of the full-expression
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct B { int x; B(T0 t) : x(t.m.v) { putchar('k'); } };
struct D : B { using B::B; };
int main() {
  { D d(T0{M{5}}); putchar('b'); if (d.x != 5) return 1; }
  putchar('\n');
  return 0;
}
