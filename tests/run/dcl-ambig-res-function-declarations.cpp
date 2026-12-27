// expect: exit 0
// [dcl.ambig.res]/1, [dcl.fct]/3: redundant parentheses around a parameter's declarator-id and its ptr-operators declare
// the parameter as without them ([dcl.meaning.general]): `int f(int(a));` is `int f(int a);`, redeclared and defined so
// ([basic.scope.scope]/4); `Q g(M(m));` declares a function, called; `S s(int(a), int(b));` too, while `S t(int(a), 1);`
// is an object; parameters `int(*p)`, `int(&r)`, `int((b))`, `const int(*(c))` and a default argument after them
struct M { int v; M(int x) : v(x) {} };
struct Q { int w; Q(M m) : w(m.v) {} };
struct S { int v; S(int x) : v(x) {} S(int x, int y) : v(x * 10 + y) {} };
int f(int(a));
int f(int);
int f(int a) { return a + 1; }
int g2(int(*p), int(&r)) { return *p + r; }
int h(int((b)), const int(*(c)) = nullptr) { return c ? b + *c : b; }
int main() {
  M m(1);
  Q g(M(m));
  int a = 1, b = 2, x = 2;
  S s(int(a), int(b));
  S t(int(a), 1);
  int f2 = 0;
  if (f(1) != 2) f2 |= 1;
  if (g2(&x, x) != 4) f2 |= 2;
  if (h(3) != 3 || h(3, &x) != 5) f2 |= 4;
  if (g(M(3)).w != 3) f2 |= 8;
  if (s(3, 4).v != 34 || t.v != 11) f2 |= 16;
  return f2;
}
Q g(M x) { return Q(x); }
S s(int x, int y) { return S(x, y); }
