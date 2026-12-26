// expect: exit 16
// [over.match.best.general]/2, [over.call.func]/3: overload resolution among the static member
// functions of S declared before the calls, `S::f(1)`, `f(2.0)`, and `S::f('a')` in an unevaluated
// operand ([conv.prom]/2, [over.ics.rank]/4)
struct S { static int f(int) { return 1; } static int f(double) { return 2; } static inline int x = S::f(1) * 10 + f(2.0);
  static const int n = sizeof(S::f('a')); };
int main() { return S::x + S::n; }
