// expect: exit 0
// expect rtl: exit 0
// [class.temporary]/6: the forms of the list within a parameter's reference member's initializer (a comma's right
// operand, a glvalue conditional, a member of a temporary), and a parameter initialized in place by a prvalue
// conditional or comma ([expr.cond]/7, [expr.comma]/1); the operands of + are unsequenced
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct S { M m; };
int g = 1;
int f(T0 t) { putchar('f'); return t.m.v; }
int main() {
  int r = f(T0{(0, M{1})}) + f(T0{g ? M{2} : M{3}}) + f(T0{S{{4}}.m});
  putchar('|');
  r += f(g ? T0{M{5}} : T0{M{6}});
  putchar('|');
  r += f((putchar('c'), T0{M{7}}));
  putchar('\n');
  return r - 19;
}
