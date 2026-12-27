// expect: exit 0
// expect rtl: exit 0
// [class.temporary]/6, /11, [expr.call]/7, /8: two parameters, each with the temporary its reference member binds;
// the parameters are initialized in an order the draft leaves open and destroyed in the reverse order of their
// construction, each just before its temporary (Clang: left to right, GCC: right to left)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct T1 { const M& m; ~T1() { putchar('t'); } };
int f(T0 a, T1 b) { putchar('f'); return a.m.v + b.m.v; }
void h(int) { putchar('h'); }
int main() {
  h(f(T0{M{1}}, T1{M{2}}));
  putchar('\n');
  return 0;
}
