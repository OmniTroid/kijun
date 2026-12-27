// expect: exit 0
// expect rtl: exit 0
// [class.temporary]/6, [expr.call]/7: static and non-static member functions with such a parameter; the operands of
// + are unsequenced ([intro.execution]/10), so the calls and the destructions come in either order
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct S {
  static int f(T0 t) { putchar('f'); return t.m.v; }
  int g(T0 t) { putchar('g'); return t.m.v; }
};
int main() {
  S s;
  int r = S::f(T0{M{1}}) + s.g(T0{M{2}});
  putchar('\n');
  return r - 3;
}
