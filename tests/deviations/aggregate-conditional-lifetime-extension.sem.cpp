// expect: exit 0
// [class.temporary]/6, [expr.cond]/7: the operand of a prvalue conditional initializes the variable, so the temporary
// its reference member binds persists for the variable's lifetime (S44)
int t = 0;
int g = 1;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; };
int main() {
  int x;
  { T a = g ? T{M{1}} : T{M{2}}; x = t; }
  return x == 0 && t == 1 ? 0 : 1;
}
