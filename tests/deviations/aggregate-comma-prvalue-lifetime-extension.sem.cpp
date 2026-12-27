// expect: exit 0
// [class.temporary]/6, [expr.comma]/1, [dcl.init.general]/16.6.1: the right operand of a prvalue comma initializes the
// variable, so the temporary its reference member binds persists for the variable's lifetime (S44)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; };
int main() {
  int x;
  { T a = (0, T{M{1}}); x = t; }
  return x == 0 && t == 1 ? 0 : 1;
}
