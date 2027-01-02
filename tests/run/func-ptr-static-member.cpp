// expect: exit 0
// [expr.unary.op]/3, [expr.prim.id.qual], [expr.ref]/7 (S92): a static member function's address is an ordinary pointer to
// function: `&S::sf`, `S::sf` and `s.sf`, the object expression evaluated
int n = 0;
struct S { static int sf(int x) { return x * 2; } };
S& obj(S& s) { n++; return s; }
int main() {
  S s;
  int (*p)(int) = &S::sf;
  int (*q)(int) = S::sf;
  int (*t)(int) = obj(s).sf;
  return p(1) + q(2) + t(3) == 12 && n == 1 && p == q ? 0 : 1;
}
