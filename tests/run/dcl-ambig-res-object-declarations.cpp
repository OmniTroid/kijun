// expect: exit 0
// [dcl.ambig.res]/1: a parenthesized list after a declarator that could be no parameter-declaration-clause ([dcl.fct]/1:
// `M(1)`, `M(n + 1)` and `4` are no parameter-declarations) begins an initializer, `( expression-list )`
// ([dcl.init.general]/1): objects at namespace scope, at block scope, as block variables with static storage duration,
// as later declarators and in a for statement's init-statement, with one and two arguments
struct M { int v; M(int x) : v(x) {} };
struct Q { int w; Q(M m) : w(m.v) {} Q(M m, int k) : w(m.v + k) {} };
Q q(M(1));
Q q0(M(1)), q1(M(2), 3);
int main() {
  int n = 2;
  Q q2(M(n + 1));
  static Q q3(M(4));
  Q a(M(5)), q4(M(6));
  Q r(M(4), 0);
  int s = 0;
  for (Q q5(M(10)); s < 1; ++s) s += q5.w;
  int f = 0;
  if (q.w != 1 || q0.w != 1 || q1.w != 5) f |= 1;
  if (q2.w != 3 || q3.w != 4) f |= 2;
  if (a.w != 5 || q4.w != 6 || r.w != 4) f |= 4;
  if (s != 11) f |= 8;
  return f;
}
