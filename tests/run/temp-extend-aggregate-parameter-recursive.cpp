// expect: exit 0
// [class.temporary]/6, [expr.call]/7: a recursive call: each call's parameter owns its own temporary, destroyed at the
// end of the full-expression of its call, the innermost first
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int f(T0 t, int n) { putchar('f'); return n ? f(T0{M{n}}, n - 1) + t.m.v : t.m.v; }
int main() {
  int r = f(T0{M{4}}, 2);
  putchar('\n');
  return r - 7;
}
