// expect: exit 1
// expect rtl: exit 2
// expect param-end exit: exit 1
// expect param-end exit rtl: exit 2
// [expr.call]/7, [except.ctor]/2, [class.temporary]/6: an exception leaving f's body: its automatic object (4), then,
// in the reverse order of the completion of their construction, X's temporary (5) and the parameter with the
// temporary its reference member binds (3) under --order ltr, the parameter's first under rtl; the same under either
// choice of the policy (S46: under `--param-end exit` the parameter rejoins the full-expression's temporaries with
// its own).
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct M { int v; ~M() { mark(v); } };
struct T0 { const M& m; };
struct X { int v; ~X() { mark(v); } };
struct L { ~L() { mark(4); } };
int f(T0 t, int) { L l; mark(1); if (t.m.v == 3) throw 0; return 0; }
int main() {
  try { f(T0{M{3}}, X{5}.v); } catch (int) { mark(2); }
  return s == 14532 ? 1 : s == 14352 ? 2 : 0;
}
