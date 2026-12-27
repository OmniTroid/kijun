// expect: exit 0
// [class.temporary]/6, [dcl.fct.default], [expr.call]/7: a default argument whose reference member binds a temporary:
// evaluated at each call, its temporary owned by that call's parameter; and a parameter copied from another one's
// result, whose reference member refers to the first parameter's temporary
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int f(T0 t = T0{M{1}}) { putchar('f'); return t.m.v; }
T0 id(T0 t) { putchar('i'); return t; }
int main() {
  int r = f() + f();
  putchar('|');
  r += f(id(T0{M{2}}));
  putchar('\n');
  return r - 4;
}
