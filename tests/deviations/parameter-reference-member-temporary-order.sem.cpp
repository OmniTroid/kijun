// expect: exit 0
// [class.temporary]/6, /11, [expr.call]/7: the temporary a parameter's reference member binds persists for the
// parameter's lifetime and is destroyed with it, at the end of the full-expression (the policy), so before a temporary
// created after it within the parameter's initialization, which the parameter outlives by /11 (S45)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct X { int v; ~X() { t = t * 10 + 8; } };
struct T2 { const M& m; int k; };
int f(T2) { return 0; }
int main() {
  f(T2{M{1}, X{2}.v});
  return t == 18 ? 0 : 1;
}
