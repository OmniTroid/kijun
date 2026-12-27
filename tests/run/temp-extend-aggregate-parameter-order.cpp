// expect: exit 0
// [class.temporary]/6, /11, [expr.call]/7: a parameter's reference member's temporary persists for the parameter's
// lifetime and is destroyed just after it, at the end of the full-expression containing the call (the policy,
// ParamEnd.itanium, S45): after the call of h that uses f's result, with a parameter's type whose destructor is
// trivial and one whose destructor is not
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct T1 { const M& m; ~T1() { putchar('t'); } };
int f(T0 t) { putchar('f'); return t.m.v; }
int g(T1 t) { putchar('g'); return t.m.v; }
void h(int) { putchar('h'); }
int main() {
  h(f(T0{M{1}}));
  putchar('|');
  h(g(T1{M{2}}));
  putchar('\n');
  return 0;
}
