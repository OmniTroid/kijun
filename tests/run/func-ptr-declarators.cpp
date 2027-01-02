// expect: exit 0
// [dcl.meaning.general]/8, [dcl.fct]/1, [dcl.ptr] (S92): pointers to functions at namespace and block scope, initialized by `g`
// and `&g`, a const pointer, an array of them, a block static, a member, a parameter, through typedef and alias-declaration,
// called as `p(1)`, `(*p)(2)`, `(**p)(3)`
int g(int x) { return x + 1; }
int h(int x) { return x * 2; }
int (*p)(int) = g;
int (*q)(int) = &h;
typedef int (*F)(int);
using G = int(*)(int);
struct S { int (*m)(int); int k; };
int call(int (*f)(int), int v) { return f(v); }
F pick(bool b) { return b ? g : &h; }
int main() {
  int (*const c)(int) = g;
  int (*a[2])(int) = {g, &h};
  static int (*sp)(int) = h;
  S s{h, 1};
  F f = g;
  G e = &h;
  int r = p(1) + (*q)(2) + (**c)(3) + a[0](4) + a[1](5) + sp(6) + s.m(7) + f(8) + e(9) + call(g, 10) + pick(false)(11);
  // 2 + 4 + 4 + 5 + 10 + 12 + 14 + 9 + 18 + 11 + 22
  return r == 111 ? 0 : 1;
}
