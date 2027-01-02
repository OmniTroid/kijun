// expect: exit 0
// [dcl.ref], [dcl.init.ref]/5.1, /5.3.1 (S92): references to functions, lvalue and rvalue, bound directly to a function
// lvalue; a reference parameter, a function returning a reference to function through an alias, `&r` a pointer to the function
int g(int x) { return x + 1; }
using R = int(&)(int);
R id(R f) { return f; }
int twice(int (&f)(int), int v) { return f(f(v)); }
int main() {
  int (&r)(int) = g;
  int (&&rr)(int) = g;
  int (*p)(int) = &r;
  return (r(1) + rr(2) + p(3) + id(g)(4) + twice(r, 5) == 2 + 3 + 4 + 5 + 7 && p == &g) ? 0 : 1;
}
